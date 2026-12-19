#!/usr/bin/env python3
"""autopilot.py - lane following + self-parking for the IRIS-CV1 car (runs on the laptop).

    pip install opencv-python numpy
    python tools/autopilot.py                  # laptop on the IRIS-CV1 Wi-Fi

Leave it running. It does nothing until LANE FOLLOW or PARK is pressed on the dashboard
(or L / P in its window). Then it takes the camera, shows what it sees (both lane lines,
the lane centre, the steering dot) and drives. Press STOP / any other mode on the phone
and it lets go of the camera; the phone dashboard takes the video back by itself
(or reload it).

Window keys:  L = lane follow   P = park   SPACE = stop   Q = quit
"""
import argparse
import os
import sys
import threading
import time
import urllib.parse
import urllib.request

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from carlink import Car  # noqa: E402
from lane_vision import LaneVision, draw, find_slot  # noqa: E402
from pilot import Pilot  # noqa: E402

ACTIVE = ("lane", "park")


class Camera:
    """Reads the ESP32-CAM MJPEG stream in the background and keeps only the newest frame."""

    def __init__(self, stream_url):
        u = urllib.parse.urlsplit(stream_url)
        self.url, self.kick_url = stream_url, f"{u.scheme}://{u.hostname}/kick"   # /kick lives on port 80
        self.frame, self.t, self.alive, self.err = None, 0.0, False, None
        self.thread = None

    def start(self):
        self.stop()
        try:                                         # end whatever stream the camera is serving (e.g. the phone)
            urllib.request.urlopen(self.kick_url, timeout=2).read()
        except OSError:
            pass
        time.sleep(0.4)
        self.alive, self.frame, self.err = True, None, None
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def stop(self):
        self.alive = False
        if self.thread:
            self.thread.join(timeout=2)
        self.thread = None

    def _run(self):
        url = self.url
        while self.alive:
            try:
                s = urllib.request.urlopen(url, timeout=4)
                buf = b""
                while self.alive:
                    chunk = s.read1(65536)                   # whatever has arrived, no waiting for a full block
                    if not chunk:
                        raise ConnectionError("stream ended")
                    buf += chunk
                    b = buf.rfind(b"\xff\xd9")                      # newest COMPLETE frame: last end marker...
                    a = buf.rfind(b"\xff\xd8", 0, b) if b >= 0 else -1    # ...and the start marker before it
                    if a >= 0 and b >= 0:
                        img = cv2.imdecode(np.frombuffer(buf[a:b + 2], np.uint8), cv2.IMREAD_COLOR)
                        buf = buf[b + 2:]
                        if img is not None:
                            self.frame, self.t = img, time.time()
                    elif len(buf) > 1_500_000:
                        buf = b""
                s.close()
            except Exception as e:                   # noqa: BLE001  camera busy / Wi-Fi blip: retry
                self.err = str(e)
                time.sleep(1.0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="192.168.4.1", help="the car (main ESP32)")
    ap.add_argument("--cam", default=None, help="camera stream URL, default from the car (http://192.168.4.100:81/stream)")
    ap.add_argument("--gear", type=int, default=2, help="gear while self-driving (the car caps it at 3)")
    ap.add_argument("--start", choices=ACTIVE, help="switch the car into this mode at start")
    ap.add_argument("--no-window", action="store_true", help="no video window (prints status instead)")
    args = ap.parse_args()

    show = not args.no_window
    car = None
    cam = None
    vis, pil = LaneVision(), Pilot()
    active, last_status, last_pilot_msg, last_print = None, "", 0.0, 0.0
    look_sent, beeped = None, False
    print("IRIS-CV1 autopilot - waiting for LANE FOLLOW or PARK (keys in the window: L, P, SPACE, Q)")

    while True:
        # ---------------- connection to the car ----------------
        if car is None or not car.connected:
            try:
                car = Car(args.host)
                time.sleep(0.3)
                stream = args.cam or "http://" + car.hello.get("camIp", "192.168.4.100") + ":81/stream"
                cam = cam or Camera(stream)
                print("connected to", car.hello.get("fw", "car"), "| camera", stream)
                if args.start:
                    car.mode(args.start)
                    args.start = None
            except OSError as e:
                print("can't reach the car (", e, ") - is this laptop on the IRIS-CV1 Wi-Fi? retrying...")
                time.sleep(2)
                continue

        tele = car.telemetry or {}
        mode = tele.get("mode")
        now = time.time()

        # ---------------- start / stop with the car's mode ----------------
        if mode in ACTIVE and active != mode:
            print("->", mode.upper(), "- taking the camera")
            vis.reset(); pil.reset()
            active, beeped, look_sent = mode, False, None
            car.gear(args.gear)
            if not cam.alive:
                cam.start()
        elif mode not in ACTIVE and active:
            print("-> mode is", mode, "- releasing the camera (the phone takes the video back)")
            car.drive(0, 0, 0)
            cam.stop()
            active = None
            if show:
                cv2.destroyAllWindows()

        key = -1
        if active:
            frame, age = cam.frame, now - cam.t
            if frame is None or age > 0.6:
                car.drive(0, 0, 0)
                status = "waiting for the camera..." if frame is None else "camera not updating - stopped"
                res = None
            else:
                res = vis.process(frame)
                vx, vy, w, status = pil.step(res, tele, now, active)
                if pil.want_vision_reset:
                    vis.reset(); pil.want_vision_reset = False
                car.drive(vx, vy, w)
                # camera tilt: lane view normally, tilted down while lining up a parking slot
                if pil.look != look_sent:
                    cal = tele.get("tiltCal") or {}
                    if pil.look == "down" and "low" in cal:
                        car.send({"t": "tilt", "a": cal["low"]})
                    elif tele.get("laneTilt") is not None:
                        car.send({"t": "tilt", "preset": "lane"})
                    look_sent = pil.look
                if status == "parked" and not beeped:
                    car.buzz(1319, 120); beeped = True
                if show:
                    info = [f"{active.upper()}  {status}",
                            f"lines {res.n_lines}  offset {res.offset:+.2f}" if res.offset is not None else f"lines {res.n_lines}",
                            f"dist {tele.get('dist')} cm   IR {tele.get('line')}"]
                    view = draw(frame, res, info, find_slot(res) if active == "park" else None, pil.target_off)
                    cv2.imshow("IRIS-CV1 autopilot", cv2.resize(view, (view.shape[1] * 2, view.shape[0] * 2)))
            if now - last_pilot_msg > 0.25:
                msg = {"t": "pilot", "state": status, "mode": active}
                if res is not None:
                    msg.update({"lines": res.n_lines, "obj": len(res.obstacles),
                                "off": None if res.offset is None else round(res.offset, 2)})
                car.send(msg); last_pilot_msg = now
            if status != last_status and (not show or now - last_print > 0.5):
                print(f"[{active}] {status}"); last_status, last_print = status, now
            if show:
                key = cv2.waitKey(1) & 0xFF
            else:
                time.sleep(0.02)
        else:
            if show:
                idle = np.zeros((120, 520, 3), np.uint8)
                cv2.putText(idle, "IRIS-CV1 autopilot: waiting", (10, 40), cv2.FONT_HERSHEY_SIMPLEX, 0.8, (255, 255, 255), 2)
                cv2.putText(idle, "press LANE FOLLOW / PARK on the phone, or L / P here", (10, 80), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (180, 180, 180), 1)
                cv2.imshow("IRIS-CV1 autopilot", idle)
                key = cv2.waitKey(100) & 0xFF
            else:
                time.sleep(0.1)

        if key in (ord("l"), ord("L")):
            car.mode("lane")
        elif key in (ord("p"), ord("P")):
            car.mode("park")
        elif key == ord(" "):
            car.stop()
        elif key in (ord("q"), ord("Q"), 27):
            if active:
                car.stop()
            cam and cam.stop()
            car.close()
            break


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nstopped")
