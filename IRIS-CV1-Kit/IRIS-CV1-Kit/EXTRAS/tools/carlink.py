"""carlink.py — talk to the IRIS-CV1 car from Python (standard library only).

This is the same protocol the dashboard uses, so the future OpenCV lane-keeping
script can simply do:

    from carlink import Car
    car = Car("192.168.4.1")
    car.mode("auto")              # gear capped at AUTO_MAX_GEAR by the firmware
    car.gear(2)
    car.drive(vx=0.0, vy=0.6, w=-0.2)   # call this >= every 0.3 s while driving
    print(car.telemetry)          # latest sensor dict from the car
    car.stop(); car.close()

The firmware stops the wheels if no drive message arrives for 500 ms, so a
crashed script can't leave the car running.
"""
import base64
import json
import os
import socket
import struct
import threading
import time


class Car:
    def __init__(self, host="192.168.4.1", port=81, timeout=5.0):
        self.host, self.port = host, port
        self.telemetry = {}
        self.hello = {}
        self.last_error = None
        self._lock = threading.Lock()
        self._sock = socket.create_connection((host, port), timeout=timeout)
        self._handshake()
        self._sock.settimeout(None)
        self._alive = True
        self._reader = threading.Thread(target=self._read_loop, daemon=True)
        self._reader.start()

    # ------------------------------------------------------------ commands
    def drive(self, vx=0.0, vy=0.0, w=0.0):
        """vx: strafe (+right), vy: forward (+), w: rotate (+clockwise); each -1..1
        as a fraction of the current gear's speed ceiling."""
        c = lambda v: max(-1.0, min(1.0, float(v)))
        self.send({"t": "drive", "vx": round(c(vx), 3), "vy": round(c(vy), 3), "w": round(c(w), 3)})

    def stop(self):
        self.send({"t": "stop"})

    def gear(self, g):
        self.send({"t": "gear", "g": int(g)})

    def mode(self, m):
        """'manual' | 'auto' | 'track' | 'avoid' | 'follow'"""
        self.send({"t": "mode", "m": m})

    def led(self, on):
        self.send({"t": "led", "on": bool(on)})

    def buzz(self, hz=1000, ms=150):
        self.send({"t": "buzz", "hz": int(hz), "ms": int(ms)})

    def wheel(self, m, v):
        """Spin a single wheel (1=FL 2=RL 3=FR 4=RR) at v in -1..1. Repeat to keep it going."""
        self.send({"t": "wheel", "m": int(m), "v": float(v)})

    def send(self, obj):
        self._send_frame(json.dumps(obj, separators=(",", ":")).encode(), opcode=0x1)

    def close(self):
        try:
            self.stop()
            self._send_frame(b"", opcode=0x8)
        except OSError:
            pass
        self._alive = False
        self._sock.close()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    # ----------------------------------------------------------- websocket
    def _handshake(self):
        key = base64.b64encode(os.urandom(16)).decode()
        req = (
            f"GET / HTTP/1.1\r\nHost: {self.host}:{self.port}\r\nUpgrade: websocket\r\n"
            f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n"
        )
        self._sock.sendall(req.encode())
        resp = b""
        while b"\r\n\r\n" not in resp:
            chunk = self._sock.recv(1024)
            if not chunk:
                raise ConnectionError("car closed the connection during handshake")
            resp += chunk
        head, _, rest = resp.partition(b"\r\n\r\n")
        if b" 101 " not in head.split(b"\r\n")[0]:
            raise ConnectionError("websocket handshake failed: " + head.decode(errors="replace"))
        self._buf = rest

    def _send_frame(self, payload, opcode):
        header = bytearray([0x80 | opcode])
        n = len(payload)
        if n < 126:
            header.append(0x80 | n)
        elif n < 65536:
            header += bytes([0x80 | 126]) + struct.pack("!H", n)
        else:
            header += bytes([0x80 | 127]) + struct.pack("!Q", n)
        mask = os.urandom(4)
        masked = bytes(b ^ mask[i % 4] for i, b in enumerate(payload))
        with self._lock:
            self._sock.sendall(bytes(header) + mask + masked)

    def _recv_exact(self, n):
        while len(self._buf) < n:
            chunk = self._sock.recv(4096)
            if not chunk:
                raise ConnectionError("connection closed")
            self._buf += chunk
        out, self._buf = self._buf[:n], self._buf[n:]
        return out

    def _read_loop(self):
        try:
            while self._alive:
                b1, b2 = self._recv_exact(2)
                opcode, n = b1 & 0x0F, b2 & 0x7F
                if n == 126:
                    n = struct.unpack("!H", self._recv_exact(2))[0]
                elif n == 127:
                    n = struct.unpack("!Q", self._recv_exact(8))[0]
                mask = self._recv_exact(4) if b2 & 0x80 else None
                data = self._recv_exact(n)
                if mask:
                    data = bytes(b ^ mask[i % 4] for i, b in enumerate(data))
                if opcode == 0x1:
                    self._on_text(data)
                elif opcode == 0x9:                      # ping -> pong
                    self._send_frame(data, opcode=0xA)
                elif opcode == 0x8:
                    break
        except (OSError, ConnectionError):
            pass
        self._alive = False

    def _on_text(self, data):
        try:
            msg = json.loads(data)
        except ValueError:
            return
        t = msg.get("t")
        if t == "tele":
            self.telemetry = msg
        elif t == "hello":
            self.hello = msg
        elif t == "err":
            self.last_error = msg.get("msg")

    @property
    def connected(self):
        return self._alive


def hold(car, seconds, vx=0.0, vy=0.0, w=0.0, period=0.1):
    """Keep sending the same drive command for `seconds` (the firmware needs a steady stream)."""
    end = time.time() + seconds
    while time.time() < end:
        car.drive(vx, vy, w)
        time.sleep(period)
