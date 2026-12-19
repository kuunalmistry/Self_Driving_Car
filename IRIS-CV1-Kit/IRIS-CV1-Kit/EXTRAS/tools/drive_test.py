#!/usr/bin/env python3
"""drive_test.py — drive the car from Python with the same messages as the dashboard.

This proves the laptop (and later the OpenCV script) can control the car.
Standard library only.

    python3 tools/drive_test.py                 # car at 192.168.4.1, gear 2
    python3 tools/drive_test.py --gear 3
    python3 tools/drive_test.py --host 127.0.0.1   # against tools/mock_car.py

PUT THE CAR ON THE FLOOR WITH ~1 m OF SPACE, or lift it so the wheels spin freely.
Ctrl+C stops the car immediately.
"""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from carlink import Car, hold  # noqa: E402

SEQUENCE = [
    # (label,           seconds, vx,   vy,   w)
    ("forward",          1.0,   0.0,  1.0,  0.0),
    ("backward",         1.0,   0.0, -1.0,  0.0),
    ("strafe right",     1.0,   1.0,  0.0,  0.0),
    ("strafe left",      1.0,  -1.0,  0.0,  0.0),
    ("rotate clockwise", 0.8,   0.0,  0.0,  1.0),
    ("rotate counter",   0.8,   0.0,  0.0, -1.0),
    ("diagonal fwd-R",   1.0,   1.0,  1.0,  0.0),
    ("diagonal back-L",  1.0,  -1.0, -1.0,  0.0),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="192.168.4.1")
    ap.add_argument("--gear", type=int, default=2)
    ap.add_argument("--auto", action="store_true", help="use 'auto' mode (gear capped like the CV script)")
    args = ap.parse_args()

    print(f"connecting to ws://{args.host}:81/ ...")
    car = Car(args.host)
    time.sleep(0.3)
    print("connected:", car.hello.get("fw", "?"), "| camera at", car.hello.get("camIp", "?"))
    car.mode("auto" if args.auto else "manual")
    car.gear(args.gear)
    car.buzz(1200, 100)
    try:
        for label, secs, vx, vy, w in SEQUENCE:
            print(f"  {label:<18}", end="", flush=True)
            hold(car, secs, vx, vy, w)
            t = car.telemetry
            print(f" motors={t.get('motors')}  dist={t.get('dist')}  line={t.get('line')}")
            car.stop()
            time.sleep(0.4)

        print("  dead-man check: sending ONE drive message and then going silent...")
        car.drive(0, 0.5, 0)
        time.sleep(0.2)
        moving = any(car.telemetry.get("motors", [0]))
        time.sleep(0.8)
        stopped = not any(car.telemetry.get("motors", [1]))
        print(f"    moving after 0.2 s: {moving}   stopped by itself after 1.0 s: {stopped}")
        print("done." if stopped else "WARNING: car did not stop by itself!")
    except KeyboardInterrupt:
        print("\ninterrupted")
    finally:
        car.close()


if __name__ == "__main__":
    main()
