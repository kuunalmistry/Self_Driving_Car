#!/usr/bin/env python3
"""mock_car.py — a fake IRIS-CV1 car on your laptop (standard library only).

Speaks the same WebSocket protocol as firmware/iris_main, so you can try the
dashboard and Python scripts without the car:

    python3 tools/mock_car.py
    open http://localhost:8000/           (dashboard; it connects to ws://localhost:81)
    python3 tools/drive_test.py --host 127.0.0.1

The drive maths, gear cap and 500 ms dead-man timeout mirror the firmware.
Sensor values are simulated. There is no camera.
"""
import argparse
import base64
import functools
import hashlib
import http.server
import json
import math
import random
import socket
import socketserver
import struct
import threading
import time
from pathlib import Path

GEAR_CEIL = [0, 20, 40, 60, 80, 100]
TILT_DEFAULTS = {"low": 40, "high": 140, "center": 90}   # mirrors config.h (calibration replaces these)
BRAKE_CM, BRAKE_SLOW_ZONE = 20, 2.0
TILT_DPS = 90
AUTO_MAX_GEAR, MOTOR_MIN, MOTOR_MAX, DEADZONE, TIMEOUT = 3, 40, 100, 0.10, 0.5
MODES = ["manual", "auto", "track", "avoid", "follow", "lane", "park"]


def throttle_to_motor(th):
    return 0 if th <= 0 else min(MOTOR_MAX, round(MOTOR_MIN + th / 100 * (MOTOR_MAX - MOTOR_MIN)))


def mix(vx, vy, w, gear):
    c = lambda v: max(-1.0, min(1.0, v))
    vx, vy, w = c(vx), c(vy), c(w)
    wh = [vy + vx + w, vy - vx + w, vy - vx - w, vy + vx - w]
    mx = max(1.0, *(abs(v) for v in wh))
    out = []
    for v in wh:
        f = v / mx
        m = 0 if abs(f) < DEADZONE else throttle_to_motor(abs(f) * GEAR_CEIL[gear])
        out.append(m if f > 0 else -m)
    return out


class CarState:
    def __init__(self):
        self.lock = threading.Lock()
        self.mode, self.gear, self.led = "manual", 3, False
        self.cmd, self.last_cmd, self.wheel = (0.0, 0.0, 0.0), 0.0, None
        self.motors = [0, 0, 0, 0]
        self.clients = []
        self.tilt, self.tilt_target, self.lane_tilt, self.last_step = 90.0, 90, None, time.time()
        self.cal, self.unlocked = dict(TILT_DEFAULTS), False
        self.brake_on, self.brake_cm, self.braking, self.near, self.dist = True, BRAKE_CM, False, 0, 99.0
        self.pilot, self.pilot_t = None, 0.0
        self.fake_dist = None   # test hook: {"t":"_dist","cm":12}

    # ----- tilt calibration (mirrors iris_main.ino) -----
    def t_lo(self): return 0 if self.unlocked else min(self.cal["low"], self.cal["high"])
    def t_hi(self): return 180 if self.unlocked else max(self.cal["low"], self.cal["high"])
    def t_up(self): return 1 if self.cal["high"] >= self.cal["low"] else -1
    def in_cal(self, a): return min(self.cal["low"], self.cal["high"]) <= a <= max(self.cal["low"], self.cal["high"])
    def clamp(self, a): return max(self.t_lo(), min(self.t_hi(), int(a)))
    def tilt_cfg(self):
        return {"min": self.t_lo(), "max": self.t_hi(), "center": self.cal["center"], "up": self.t_up(),
                "low": self.cal["low"], "high": self.cal["high"], "unlocked": self.unlocked}

    def eff_gear(self):
        return self.gear if self.mode == "manual" else min(self.gear, AUTO_MAX_GEAR)

    def handle(self, msg):
        t = msg.get("t")
        with self.lock:
            onboard = self.mode in ("track", "avoid", "follow")
            if t == "drive" and not onboard:
                self.cmd = (msg.get("vx", 0), msg.get("vy", 0), msg.get("w", 0))
                self.wheel, self.last_cmd = None, time.time()
            elif t == "stop":
                self.mode = "manual"            # v1.3: STOP always drops back to manual
                self.cmd, self.wheel = (0, 0, 0), None
            elif t == "gear":
                self.gear = max(1, min(5, int(msg.get("g", self.gear))))
            elif t == "mode" and msg.get("m") in MODES:
                self.mode, self.cmd, self.wheel = msg["m"], (0, 0, 0), None
                print("[mock] mode", self.mode)
            elif t == "pilot":                  # status from the laptop autopilot, echoed in telemetry
                self.pilot, self.pilot_t = {k: v for k, v in msg.items() if k != "t"}, time.time()
            elif t == "led":
                self.led = msg.get("on", not self.led)
            elif t == "buzz":
                print(f"[mock] beep {msg.get('hz')} Hz {msg.get('ms')} ms")
            elif t == "wheel":
                self.mode, self.wheel, self.last_cmd = "manual", (int(msg["m"]) - 1, float(msg["v"])), time.time()
            elif t == "_dist":
                self.fake_dist = msg.get("cm")
            elif t == "brake":
                if "on" in msg: self.brake_on = bool(msg["on"])
                if "cm" in msg: self.brake_cm = max(5, min(100, int(msg["cm"])))
            elif t in ("tilt", "servo"):
                clamp = self.clamp
                if "unlock" in msg:
                    self.unlocked = bool(msg["unlock"])
                    if not self.unlocked: self.tilt_target = clamp(self.tilt_target)
                elif msg.get("resetCal"):
                    self.cal = dict(TILT_DEFAULTS); self.tilt_target = clamp(self.tilt_target)
                elif msg.get("set") in ("low", "high"):
                    a, which = int(self.tilt_target), msg["set"]
                    other = self.cal["high"] if which == "low" else self.cal["low"]
                    if abs(a - other) < 10: return {"t": "err", "msg": "lowest and highest are too close together"}
                    self.cal[which] = a
                    if not self.in_cal(self.cal["center"]): self.cal["center"] = (self.cal["low"] + self.cal["high"]) // 2
                    if self.lane_tilt is not None and not self.in_cal(self.lane_tilt): self.lane_tilt = None
                elif msg.get("set") == "center":
                    if not self.in_cal(self.tilt_target): return {"t": "err", "msg": "straight-ahead must be between lowest and highest"}
                    self.cal["center"] = int(self.tilt_target)
                elif msg.get("save") == "lane":
                    self.lane_tilt = clamp(self.tilt_target)
                elif msg.get("preset") == "center":
                    self.tilt_target = self.cal["center"]
                elif msg.get("preset") == "lane":
                    if self.lane_tilt is None:
                        return {"t": "err", "msg": "no lane view saved yet"}
                    self.tilt_target = self.lane_tilt
                elif "d" in msg:
                    d = int(msg["d"])
                    self.tilt_target = clamp(self.tilt_target + d * self.t_up())
                elif "a" in msg:
                    self.tilt_target = clamp(msg["a"])
            elif t == "ping":
                return {"t": "pong", "id": msg.get("id")}
        return None

    def step(self):
        with self.lock:
            now = time.time()
            dt, self.last_step = min(0.1, now - self.last_step), now
            diff, mx = self.tilt_target - self.tilt, (40 if self.unlocked else TILT_DPS) * dt
            # ultrasonic + self-braking (same rule as the firmware)
            self.dist = self.fake_dist if self.fake_dist is not None else 40 + 30 * math.sin(now / 2)
            self.near = self.near + 1 if 0 < self.dist < self.brake_cm else 0
            self.braking = self.brake_on and self.near >= 2
            self.tilt = self.tilt_target if abs(diff) <= mx else self.tilt + (mx if diff > 0 else -mx)
            if self.mode in ("manual", "auto", "lane", "park"):
                if now - self.last_cmd > TIMEOUT:
                    self.cmd, self.wheel = (0, 0, 0), None
                if self.wheel:
                    m = [0, 0, 0, 0]
                    v = throttle_to_motor(abs(self.wheel[1]) * GEAR_CEIL[self.eff_gear()])
                    m[self.wheel[0]] = v if self.wheel[1] > 0 else -v
                    self.motors = m
                else:
                    vx, vy, w = self.cmd
                    if vy > 0 and self.brake_on and self.mode != "park":
                        if self.braking: vy = 0
                        elif 0 < self.dist < self.brake_cm * BRAKE_SLOW_ZONE:
                            vy *= max(0.0, min(1.0, (self.dist - self.brake_cm) / (self.brake_cm * (BRAKE_SLOW_ZONE - 1))))
                    self.motors = mix(vx, vy, w, self.eff_gear())
            else:  # pretend the on-board mode is cruising forward
                self.motors = mix(0, 1, 0.2 * math.sin(now), self.eff_gear())

    def telemetry(self):
        t = time.time()
        d = self.dist
        raw = [random.randint(300, 900), random.randint(2500, 3200), random.randint(300, 900)]
        with self.lock:
            return {"t": "tele", "dist": round(d, 1), "line": [int(v >= 2000) for v in raw], "lineRaw": raw,
                    "lifted": False, "gear": self.gear, "effGear": self.eff_gear(), "mode": self.mode,
                    "motors": self.motors, "led": self.led, "tilt": round(self.tilt), "tiltTarget": self.tilt_target,
                    "laneTilt": self.lane_tilt, "tiltCal": self.tilt_cfg(), "brk": self.braking, "brkOn": self.brake_on,
                    "brkCm": self.brake_cm, "pilot": self.pilot if t - self.pilot_t < 1.5 else None, "sta": len(self.clients), "up": int(t * 1000) % 10**9}


STATE = CarState()
GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def ws_send(sock, text):
    data = text.encode()
    n = len(data)
    head = bytes([0x81, n]) if n < 126 else bytes([0x81, 126]) + struct.pack("!H", n)
    sock.sendall(head + data)


class WSHandler(socketserver.BaseRequestHandler):
    def recv_exact(self, n):
        out = b""
        while len(out) < n:
            chunk = self.request.recv(n - len(out))
            if not chunk:
                raise ConnectionError
            out += chunk
        return out

    def handle(self):
        s = self.request
        req = b""
        while b"\r\n\r\n" not in req:
            chunk = s.recv(1024)
            if not chunk:
                return
            req += chunk
        key = next((l.split(b":", 1)[1].strip() for l in req.split(b"\r\n") if l.lower().startswith(b"sec-websocket-key")), None)
        if not key:
            return
        acc = base64.b64encode(hashlib.sha1(key + GUID.encode()).digest()).decode()
        s.sendall(f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                  f"Sec-WebSocket-Accept: {acc}\r\n\r\n".encode())
        lock = threading.Lock()
        with STATE.lock:
            STATE.clients.append((s, lock))
        print("[mock] client connected")
        with lock:
            ws_send(s, json.dumps({"t": "hello", "fw": "mock-car", "camIp": "192.168.4.100",
                                   "gears": GEAR_CEIL[1:], "autoMaxGear": AUTO_MAX_GEAR, "timeoutMs": 500, "tilt": STATE.tilt_cfg(),
                                   "brake": {"on": STATE.brake_on, "cm": STATE.brake_cm}}))
        try:
            while True:
                b1, b2 = self.recv_exact(2)
                op, n = b1 & 0x0F, b2 & 0x7F
                if n == 126:
                    n = struct.unpack("!H", self.recv_exact(2))[0]
                elif n == 127:
                    n = struct.unpack("!Q", self.recv_exact(8))[0]
                mask = self.recv_exact(4) if b2 & 0x80 else b"\0\0\0\0"
                data = bytes(b ^ mask[i % 4] for i, b in enumerate(self.recv_exact(n)))
                if op == 0x8:
                    break
                if op == 0x1:
                    reply = STATE.handle(json.loads(data))
                    if reply:
                        with lock:
                            ws_send(s, json.dumps(reply))
        except (ConnectionError, OSError, ValueError):
            pass
        finally:
            with STATE.lock:
                STATE.clients = [c for c in STATE.clients if c[0] is not s]
                if not STATE.clients:
                    STATE.mode, STATE.cmd, STATE.wheel = "manual", (0, 0, 0), None
            print("[mock] client left")


def ticker():
    last_tele = 0.0
    while True:
        STATE.step()
        if time.time() - last_tele >= 0.1:
            last_tele = time.time()
            msg = json.dumps(STATE.telemetry())
            with STATE.lock:
                clients = list(STATE.clients)
            for s, lock in clients:
                try:
                    with lock:
                        ws_send(s, msg)
                except OSError:
                    pass
        time.sleep(0.02)


class ThreadedTCP(socketserver.ThreadingMixIn, socketserver.TCPServer):
    daemon_threads = True
    allow_reuse_address = True


FRAMES = [p.read_bytes() for p in sorted((Path(__file__).resolve().parent / "mock_frames").glob("*.jpg"))]


class MockCamHandler(http.server.BaseHTTPRequestHandler):
    """Fake ESP32-CAM, same endpoints as iris_cam.ino: /stream (one viewer at a time), /kick,
    /status, /control, /capture. Test-only extras: /_restart (simulate a camera reboot) and
    /_freeze (stream keeps the connection open but stops sending frames)."""
    DEFAULTS = {"vflip": 1, "hmirror": 0}   # iris_cam.ino FLIP_VERTICAL / MIRROR
    framesize, gen, active_gen, frames, frozen = "qvga", 0, -1, 0, False
    orient = dict(DEFAULTS)
    boot = time.time()

    def log_message(self, *a):
        pass

    def _send(self, body, ctype="application/json"):
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def _status(self):
        C = MockCamHandler
        return json.dumps({"ip": "mock", "framesize": C.framesize, "quality": 12, **C.orient,
                           "gen": C.active_gen, "frames": C.frames, "rssi": -40, "psram": True,
                           "up": int((time.time() - C.boot) * 1000)}).encode()

    def do_GET(self):
        C = MockCamHandler
        path = self.path.split("?")[0]
        if path == "/stream":
            self.send_response(200)
            self.send_header("Content-Type", "multipart/x-mixed-replace;boundary=123456789000000000000987654321")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            i, my_gen, my_boot = 0, C.gen, C.boot
            C.active_gen, C.frames = my_gen, 0
            try:
                while C.gen == my_gen and C.boot == my_boot:
                    if C.frozen:
                        time.sleep(0.1)
                        continue
                    f = FRAMES[i % len(FRAMES)]
                    self.wfile.write(b"\r\n--123456789000000000000987654321\r\n")
                    self.wfile.write(f"Content-Type: image/jpeg\r\nContent-Length: {len(f)}\r\n\r\n".encode())
                    self.wfile.write(f)
                    self.wfile.flush()
                    i += 1
                    C.frames += 1
                    time.sleep(1 / 15)
            except (BrokenPipeError, ConnectionResetError):
                pass
            if C.active_gen == my_gen:
                C.active_gen = -1
        elif path == "/kick":
            C.gen += 1
            self._send(str(C.gen).encode(), "text/plain")
        elif path in ("/status", "/control"):
            q = dict(kv.split("=", 1) for kv in self.path.partition("?")[2].split("&") if "=" in kv)
            if "framesize" in q:
                C.framesize = q["framesize"]
            for key in ("vflip", "hmirror"):
                if key in q:
                    C.orient[key] = int(q[key])
            if q:
                print("[mock cam] control", q)
            self._send(self._status())
        elif path == "/_restart":
            C.boot, C.gen, C.active_gen, C.frames, C.frozen = time.time(), 0, -1, 0, False
            C.orient = dict(C.DEFAULTS)
            print("[mock cam] simulated reboot")
            self._send(b"restarted", "text/plain")
        elif path == "/_freeze":
            C.frozen = not C.frozen
            self._send(str(C.frozen).encode(), "text/plain")
        elif path == "/capture" and FRAMES:
            self._send(FRAMES[0], "image/jpeg")
        else:
            self.send_error(404)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ws-port", type=int, default=81)
    ap.add_argument("--http-port", type=int, default=8000)
    ap.add_argument("--cam-port", type=int, default=8081, help="fake camera: http://localhost:8081/stream")
    args = ap.parse_args()
    if FRAMES:
        cam = http.server.HTTPServer((  # one request at a time, like the ESP32-CAM
            "0.0.0.0", args.cam_port), MockCamHandler)
        threading.Thread(target=cam.serve_forever, daemon=True).start()
        print(f"mock camera: http://localhost:{args.cam_port}/stream  (set it in the dashboard's ⚙ settings)")
        # like the real ESP32-CAM: settings/status on port 80, separate from the one-viewer stream port
        try:
            ctl = http.server.ThreadingHTTPServer(("0.0.0.0", 80), MockCamHandler)
            threading.Thread(target=ctl.serve_forever, daemon=True).start()
        except OSError as e:
            print("mock camera: couldn't open port 80 for /status + /control:", e)
    dash = Path(__file__).resolve().parent.parent / "dashboard"
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(dash))
    httpd = ThreadedTCP(("0.0.0.0", args.http_port), handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    threading.Thread(target=ticker, daemon=True).start()
    print(f"mock car: dashboard http://localhost:{args.http_port}/   control ws://localhost:{args.ws_port}/")
    ThreadedTCP(("0.0.0.0", args.ws_port), WSHandler).serve_forever()


if __name__ == "__main__":
    main()
