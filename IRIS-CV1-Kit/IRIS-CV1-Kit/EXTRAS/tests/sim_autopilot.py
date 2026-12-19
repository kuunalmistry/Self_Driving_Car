"""Closed-loop simulator for the IRIS-CV1 autopilot.

Draws a taped floor (top-down, 1 px = 2 mm), renders what the car's camera sees with a
perspective warp, runs the REAL lane_vision + pilot code on it, and moves a virtual
mecanum car. Checks the car stays in its lane / reaches the parking slot.

    python tests/sim_autopilot.py            # all scenarios, prints PASS/FAIL
    python tests/sim_autopilot.py --save     # also writes annotated frames to tests/sim_out/
"""
import math
import os
import sys

import cv2
import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
from lane_vision import LaneVision, draw, find_slot  # noqa: E402
from pilot import Pilot  # noqa: E402

MM = 0.5                      # px per mm in the world map
W, H = 320, 240               # camera image
CAR_L, CAR_W = 213, 188       # car footprint, mm
CAM_NEAR, CAM_FAR = 170, 650  # ground seen at the bottom / top of the image, mm ahead of the car centre
HALF_NEAR, HALF_FAR = 125, 420
V_MAX, W_MAX = 260.0, 1.8     # mm/s and rad/s at full command (gear 3)
DT = 1 / 15
SAVE = "--save" in sys.argv
OUT = os.path.join(os.path.dirname(__file__), "sim_out")


class World:
    def __init__(self, size_mm=(4000, 4000), floor=(205, 205, 200), tape=(25, 25, 25), seed=1):
        self.w, self.h = int(size_mm[0] * MM), int(size_mm[1] * MM)
        rng = np.random.default_rng(seed)
        img = np.full((self.h, self.w, 3), floor, np.uint8).astype(np.int16)
        img += rng.integers(-10, 10, (self.h, self.w, 1), dtype=np.int16)        # texture
        gy = np.linspace(-18, 18, self.h)[:, None, None].astype(np.int16)           # lighting gradient
        self.img = np.clip(img + gy, 0, 255).astype(np.uint8)
        self.tape = tape
        self.boxes = []                                                             # obstacles (cx, cy, half) mm

    def line(self, pts_mm, width_mm=24):
        p = (np.array(pts_mm) * MM).astype(np.int32)
        cv2.polylines(self.img, [p], False, self.tape, max(1, int(width_mm * MM)), cv2.LINE_AA)

    def box(self, cx, cy, half=60):
        self.boxes.append((cx, cy, half))
        a = (np.array([[cx - half, cy - half], [cx + half, cy + half]]) * MM).astype(int)
        cv2.rectangle(self.img, tuple(a[0]), tuple(a[1]), (40, 90, 160), -1)


class Car:
    def __init__(self, x, y, th):
        self.x, self.y, self.th = x, y, th          # mm, mm, radians (0 = facing -y, + = clockwise)

    def fwd(self):
        return math.sin(self.th), -math.cos(self.th)

    def right(self):
        return math.cos(self.th), math.sin(self.th)

    def to_world(self, ahead, side):
        f, r = self.fwd(), self.right()
        return self.x + f[0] * ahead + r[0] * side, self.y + f[1] * ahead + r[1] * side

    def step(self, vx, vy, w, dt):
        f, r = self.fwd(), self.right()
        self.x += (f[0] * vy + r[0] * vx) * V_MAX * dt
        self.y += (f[1] * vy + r[1] * vx) * V_MAX * dt
        self.th += w * W_MAX * dt

    def corners(self):
        return [self.to_world(a, s) for a, s in ((CAR_L / 2, -CAR_W / 2), (CAR_L / 2, CAR_W / 2), (-CAR_L / 2, CAR_W / 2), (-CAR_L / 2, -CAR_W / 2))]


def camera(world, car, down=False):
    near, far, hn, hf = CAM_NEAR, CAM_FAR, HALF_NEAR, HALF_FAR
    if down:                                   # servo tilted to its lowest: sees closer, less far
        near, far, hn, hf = 0.6 * near, 0.55 * far, 0.8 * hn, 0.6 * hf
        far = max(far, near + 200)
    src = np.float32([car.to_world(far, -hf), car.to_world(far, hf),
                      car.to_world(near, hn), car.to_world(near, -hn)]) * MM
    dst = np.float32([[0, 0], [W, 0], [W, H], [0, H]])
    M = cv2.getPerspectiveTransform(src, dst)
    return cv2.warpPerspective(world.img, M, (W, H), borderMode=cv2.BORDER_REPLICATE)


def sensors(world, car):
    d = None
    for i in range(1, 120):                                   # ultrasonic: 4 m ray, ±50 mm beam
        for side in (-50, 0, 50):
            px, py = car.to_world(CAR_L / 2 + i * 10, side)
            for cx, cy, h in world.boxes:
                if abs(px - cx) < h and abs(py - cy) < h:
                    d = i * 10 / 10.0
                    break
            if d: break
        if d: break
    line = []
    for s in (-20, 0, 20):                                    # IR sensors at the front edge
        px, py = car.to_world(CAR_L / 2 - 15, s)
        u, v = int(px * MM), int(py * MM)
        val = world.img[v, u] if 0 <= v < world.h and 0 <= u < world.w else (255, 255, 255)
        line.append(1 if int(np.mean(val)) < 90 else 0)
    return {"dist": d, "line": line}


def run(world, car, mode, seconds, name, check=None, min_travel=0):
    x0, y0 = car.x, car.y
    vis, pil = LaneVision(), Pilot()
    log, frames = [], []
    for k in range(int(seconds / DT)):
        img = camera(world, car, down=locals().get("cam_down", False))
        tele = sensors(world, car)
        res = vis.process(img)
        vx, vy, w, status = pil.step(res, tele, k * DT, mode)
        if pil.want_vision_reset:
            vis.reset(); pil.want_vision_reset = False
        cam_down = pil.look == "down"
        car.step(vx, vy, w, DT)
        log.append((car.x, car.y, car.th, status, res.n_lines, tele["dist"]))
        if check:
            bad = check(car, world)
            if bad:
                return False, f"{name}: {bad} at t={k * DT:.1f}s ({status})", log
        if SAVE and k % 15 == 0:
            frames.append(draw(img, res, [status], find_slot(res) if mode == "park" else None, pil.target_off))
        if status == "parked":
            break
    moved = math.hypot(car.x - x0, car.y - y0)
    if moved < min_travel:
        return False, f"{name}: only moved {moved:.0f} mm (needed {min_travel})", log
    if SAVE and frames:
        os.makedirs(OUT, exist_ok=True)
        rows = [np.hstack(frames[i:i + 4] + [np.zeros_like(frames[0])] * (4 - len(frames[i:i + 4]))) for i in range(0, len(frames), 4)]
        cv2.imwrite(os.path.join(OUT, name + ".jpg"), np.vstack(rows[:6]))
    return True, name, log


# ------------------------------------------------------------------ scenarios
def lane_world(path_fn, half_gap, floor=(205, 205, 200), tape=(25, 25, 25), skip_right=None):
    wd = World(floor=floor, tape=tape)
    ts = np.linspace(0, 1, 400)
    c = np.array([path_fn(t) for t in ts])
    d = np.gradient(c, axis=0); d /= np.linalg.norm(d, axis=1, keepdims=True)
    n = np.stack([-d[:, 1], d[:, 0]], 1)                     # left normal (x,y) for a path heading up
    left, right = c + n * half_gap, c - n * half_gap
    wd.line(left)
    if skip_right:
        a, b = int(skip_right[0] * 400), int(skip_right[1] * 400)
        wd.line(right[:a]); wd.line(right[b:])
    else:
        wd.line(right)
    return wd, c


def in_lane_check(centre, half_gap):
    pts = np.array(centre)

    def chk(car, world):
        chk.travel = getattr(chk, "travel", None)
        dmin = np.min(np.hypot(pts[:, 0] - car.x, pts[:, 1] - car.y))
        if dmin > half_gap - 30:
            return f"left the lane (centre {dmin:.0f} mm off the middle)"
        for cx, cy, h in world.boxes:
            for px, py in car.corners():
                if abs(px - cx) < h and abs(py - cy) < h:
                    return "hit the obstacle"
        return None
    return chk


def straight(t):
    return (2000, 3800 - 3400 * t)


def curve(t):                                                  # straight, then a 90 deg left bend (R = 900 mm)
    if t < 0.35:
        return (2600, 3800 - 1800 * t / 0.35)
    a = (t - 0.35) / 0.65 * (math.pi / 2)
    return (2600 - 900 + 900 * math.cos(a), 2000 - 900 * math.sin(a))


def scenarios():
    res = []
    hg = 190                                                    # lane half-width: 380 mm lane for a 188 mm car
    # 1 straight, start off-centre and crooked
    wd, c = lane_world(straight, hg)
    res.append(run(wd, Car(2060, 3700, math.radians(10)), "lane", 10, "1_straight_offset", in_lane_check(c, hg), min_travel=1500))
    # 2 curve
    wd, c = lane_world(curve, hg)
    res.append(run(wd, Car(2600, 3700, 0), "lane", 14, "2_curve", in_lane_check(c, hg), min_travel=1500))
    # 3 white tape on a dark floor
    wd, c = lane_world(straight, hg, floor=(55, 50, 45), tape=(235, 235, 235))
    res.append(run(wd, Car(1950, 3700, math.radians(-6)), "lane", 10, "3_white_on_dark", in_lane_check(c, hg), min_travel=1500))
    # 4 blue tape on beige
    wd, c = lane_world(curve, hg, floor=(170, 200, 215), tape=(170, 80, 20))
    res.append(run(wd, Car(2600, 3700, 0), "lane", 14, "4_blue_on_beige", in_lane_check(c, hg), min_travel=1500))
    # 5 a narrower lane
    wd, c = lane_world(curve, 145)
    res.append(run(wd, Car(2600, 3700, 0), "lane", 14, "5_narrow_lane", in_lane_check(c, 145), min_travel=1500))
    # 6 right line missing for a long stretch (follows the left line at the remembered width)
    wd, c = lane_world(straight, hg, skip_right=(0.25, 0.6))
    res.append(run(wd, Car(2000, 3700, 0), "lane", 11, "6_one_line_missing", in_lane_check(c, hg), min_travel=1500))
    # 7 obstacle in the lane
    wd, c = lane_world(straight, hg)
    wd.box(2090, 2200, 40)                                    # leaves 240 mm on the left for a 188 mm car
    ok, name, log = run(wd, Car(2000, 3700, 0), "lane", 13, "7_obstacle", in_lane_check(c, hg))
    if ok:
        passed = log[-1][1] < 2200 - 350
        back = abs(log[-1][0] - 2000) < 70
        ok = passed and back
        name = f"7_obstacle (passed it: {passed}, back in the middle afterwards: {back})"
    res.append((ok, name, log))
    # 7b obstacle with no room to pass: must stop, not crash
    wd, c = lane_world(straight, hg)
    wd.box(2000, 2200, 110)
    ok, name, log = run(wd, Car(2000, 3700, 0), "lane", 14, "7b_no_room", in_lane_check(c, hg))
    stopped = log[-1][3].startswith("blocked")
    res.append((ok and stopped, f"7b_no_room (stopped in front of it: {stopped}; last status: {log[-1][3]})", log))
    # 8-9 parking on the right / left
    for side in ("R", "L"):
        wd = World()
        x0, slot_y0, slot_y1, depth = 2000, 2100, 1800, 320     # slot opening along the lane: 300 mm, depth 320 mm
        sx = x0 + hg if side == "R" else x0 - hg
        out = 1 if side == "R" else -1
        wd.line([(x0 - out * hg, 3900), (x0 - out * hg, 600)])                  # far lane line
        wd.line([(sx, 3900), (sx, slot_y0)]); wd.line([(sx, slot_y1), (sx, 600)])   # near lane line with an opening
        wd.line([(sx, slot_y0), (sx + out * depth, slot_y0)]); wd.line([(sx, slot_y1), (sx + out * depth, slot_y1)])
        wd.line([(sx + out * depth, slot_y0), (sx + out * depth, slot_y1)])        # back line
        car = Car(x0, 3700, 0)
        ok, name, log = run(wd, car, "park", 30, f"{8 if side == 'R' else 9}_park_{'right' if side == 'R' else 'left'}")
        cx, cy = (sx + out * depth / 2), (slot_y0 + slot_y1) / 2
        inside = abs(car.x - cx) < depth / 2 and abs(car.y - cy) < (slot_y0 - slot_y1) / 2
        facing = abs(((car.th - out * math.pi / 2) + math.pi) % (2 * math.pi) - math.pi) < math.radians(15)
        status = log[-1][3]
        ok = ok and status == "parked" and inside and facing
        res.append((ok, f"{name} (status: {status}; car centre {car.x - cx:+.0f},{car.y - cy:+.0f} mm from slot centre; "
                        f"heading {math.degrees(car.th):.0f} deg)", log))
    return res


if __name__ == "__main__":
    results = scenarios()
    for ok, name, _ in results:
        print(("PASS  " if ok else "FAIL  ") + name)
    print(f"\n{sum(r[0] for r in results)}/{len(results)} passed")
    sys.exit(0 if all(r[0] for r in results) else 1)
