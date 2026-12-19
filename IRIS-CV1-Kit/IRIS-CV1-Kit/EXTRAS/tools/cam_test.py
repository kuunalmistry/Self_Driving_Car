#!/usr/bin/env python3
"""cam_test.py — read the ESP32-CAM MJPEG stream into OpenCV (the future lane-keeping input).

    pip3 install opencv-python numpy
    python3 tools/cam_test.py                                  # default URL below
    python3 tools/cam_test.py --url http://192.168.4.100:81/stream

Shows the video with FPS + frame age. Press q to quit.
NOTE: the camera serves ONE stream viewer at a time - close the dashboard tab first.
"""
import argparse
import time
import urllib.request

import cv2
import numpy as np


def mjpeg_frames(url, timeout=5):
    """Yield decoded BGR frames from an MJPEG-over-HTTP stream (no FFmpeg needed)."""
    stream = urllib.request.urlopen(url, timeout=timeout)
    buf = b""
    while True:
        chunk = stream.read(4096)
        if not chunk:
            raise ConnectionError("stream ended")
        buf += chunk
        start = buf.find(b"\xff\xd8")            # JPEG start
        end = buf.find(b"\xff\xd9", start + 2)   # JPEG end
        if start != -1 and end != -1:
            jpg, buf = buf[start:end + 2], buf[end + 2:]
            frame = cv2.imdecode(np.frombuffer(jpg, np.uint8), cv2.IMREAD_COLOR)
            if frame is not None:
                yield frame
        elif len(buf) > 2_000_000:
            buf = b""                             # resync if something went wrong


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--url", default="http://192.168.4.100:81/stream")
    args = ap.parse_args()

    print("opening", args.url)
    n, t0, fps = 0, time.time(), 0.0
    for frame in mjpeg_frames(args.url):
        n += 1
        if time.time() - t0 >= 1.0:
            fps, n, t0 = n / (time.time() - t0), 0, time.time()
        h, w = frame.shape[:2]
        cv2.putText(frame, f"{w}x{h}  {fps:.1f} fps", (8, 22), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)
        cv2.imshow("IRIS-CV1 camera (q to quit)", frame)
        if cv2.waitKey(1) & 0xFF == ord("q"):
            break
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
