"""pilot.py - the decision-making part of the IRIS-CV1 autopilot (no camera / network code).

    Pilot.step(res, tele, now, mode) -> (vx, vy, w, status)

res  : LaneResult from lane_vision.LaneVision.process()
tele : latest telemetry dict from the car (uses "dist" = ultrasonic cm, "line" = IR sensors)
mode : "lane" or "park"
vx, vy, w are the same drive values the joystick sends (-1..1): vx + = slide right,
vy + = forward, w + = rotate clockwise. The car caps the gear at AUTO_MAX_GEAR.

Every tuning number is at the top of this file.
"""
import math

import numpy as np

from lane_vision import find_slot, cross_line, find_opening

# ---- lane keeping ----
BASE_SPEED = 0.85     # forward command on a straight, well-centred lane
SLOW_TURN = 0.6       # forward speed cut at a sharp curve
KX = 0.9              # slide toward the lane centre (mecanum strafe) per unit offset
KH = 1.4              # rotate to follow the lane direction, per radian
KO = 0.25             # extra rotation from offset
SMOOTH = 0.5          # 0 = no smoothing, 0.9 = very smooth
LOST_HOLD = 0.3       # s: keep the last command when the lines vanish briefly
LOST_STOP = 1.2       # s: after this, stop and wait for the lane to come back
# ---- obstacles in the lane ----
SLOW_CM = 50          # slow down when something is this close ahead
DODGE_CM = 35         # sidestep inside the lane when it gets this close
CLEAR_CM = 60         # obstacle counts as passed when the way ahead is clearer than this...
CLEAR_S = 0.5         # ...for this long
PASS_S = 2.2          # after the object leaves the camera view at the bottom, keep the offset this long (car body passing)
DODGE_SPEED = 0.6     # forward speed while passing
CORRIDOR = 0.32       # the car's path, as a fraction of the lane width (each side of centre)
CAM_DODGE = 0.15      # dodge when an object in the path reaches this far down the lane view (0 = top of the lane view)
DODGE_OFF = 0.55      # how far to shift, as a fraction of half the lane width
# ---- parking ----
PARK_SPEED = 0.55     # forward speed while searching / approaching a slot
SLOT_CONFIRM = 3      # frames a slot must be seen before committing to it
SLOT_GONE = 3         # frames the slot must be out of view before turning to face it
ROT_W = 0.55          # rotate speed while turning to face the slot
ROT_MIN_S, ROT_MAX_S = 0.8, 5.0
ROT_90_S = 1.7       # backstop: time to turn ~90 deg at ROT_W, used only if no line is seen to square up on
ALIGN_MAX_S = 4.0
ENTER_SPEED = 0.45
ENTER_MIN_S, ENTER_MAX_S = 0.6, 7.0
STOP_WALL_CM = 9


def clip(v, a=1.0):
    return max(-a, min(a, v))


class Pilot:
    def __init__(self):
        self.reset()

    def reset(self):
        self.out = (0.0, 0.0, 0.0)
        self.lost_since = None
        self.target_off = 0.0
        self.dodge_dir = 0           # +1 = passing on the right, -1 = on the left
        self.clear_since = None
        self.pass_until = 0.0
        self.park = "search"
        self.park_t = 0.0
        self.slot_seen = 0
        self.slot_side = None
        self.slot = None
        self.slot_low = False
        self.align_ok = 0
        self.slot_gone = 0
        self.align_sub, self.line_y, self.line_ang = "start", None, 0.0
        self.want_vision_reset = False   # the caller should reset LaneVision (new lines to follow)
        self.look = "lane"               # camera tilt wanted by the pilot: "lane" (normal) or "down" (parking close-up)

    # ------------------------------------------------------------------ helpers
    def _smooth(self, cmd):
        a = SMOOTH
        self.out = tuple(a * o + (1 - a) * c for o, c in zip(self.out, cmd))
        return self.out

    def _follow(self, res, speed, now, allow_dodge, tele):
        """lane keeping (+ dodging). returns (vx, vy, w, status)"""
        if res.offset is None:
            if self.lost_since is None:
                self.lost_since = now
            age = now - self.lost_since
            if age < LOST_HOLD:
                return (*self.out, "lines lost - holding")
            if age < LOST_STOP:
                vx, vy, w = self.out
                return (0.0, vy * 0.5, w * 0.5, "lines lost - slowing")
            self.out = (0.0, 0.0, 0.0)
            return (0.0, 0.0, 0.0, "lines lost - stopped, waiting")
        self.lost_since = None
        status = "tracking" if res.n_lines == 2 else "one line (using remembered width)"

        d = tele.get("dist") if tele else None
        speed_k = 1.0
        in_path = False
        if allow_dodge:
            if d is not None and d < SLOW_CM:
                speed_k = max(0.35, (d - DODGE_CM * 0.6) / (SLOW_CM - DODGE_CM * 0.6))
            seen = [o for o in res.obstacles if o[1] + o[3] > res.y0]
            roi_h = res.h - res.y0
            in_path = False
            for ox, oy, ow, oh in seen:                                 # the camera sees things the ultrasonic beam misses
                bottom = oy + oh
                if bottom < res.y0 + CAM_DODGE * roi_h:
                    continue
                wy = (res.wn or 0.62 * res.w)
                if ox < res.w / 2 + CORRIDOR * wy and ox + ow > res.w / 2 - CORRIDOR * wy:
                    in_path = True
            if ((d is not None and d < DODGE_CM) or in_path) and self.dodge_dir == 0:
                if seen:                                               # pass on the side the object leaves more room
                    ocx = max(seen, key=lambda o: o[1] + o[3])
                    ocx = ocx[0] + ocx[2] / 2
                    self.dodge_dir = -1 if ocx > res.c_near else 1
                else:
                    self.dodge_dir = 1 if res.offset >= 0 else -1
                self.clear_since, self.pass_until = None, 0.0
            if self.dodge_dir:
                self.target_off = -self.dodge_dir * DODGE_OFF
                status = "obstacle - passing on the " + ("right" if self.dodge_dir > 0 else "left")
                speed = min(speed, DODGE_SPEED)
                if (d is None or d > CLEAR_CM) and not seen:           # gone from the sensor AND the camera
                    if self.clear_since is None:
                        self.clear_since = now
                    if now - self.clear_since > CLEAR_S and self.pass_until == 0:
                        self.pass_until = now + PASS_S
                else:
                    self.clear_since, self.pass_until = None, 0.0
                if self.pass_until and now > self.pass_until:
                    self.dodge_dir, self.pass_until, self.tried_other = 0, 0.0, False
            else:
                self.target_off *= 0.85                                # drift back to the centre
        else:
            self.target_off = 0.0
        e = res.offset - self.target_off
        vx = clip(KX * e, 0.7)
        w = clip(KH * res.heading + KO * e, 0.8)
        vy = speed * (1 - SLOW_TURN * min(1, abs(res.heading) / 0.6)) * (1 - 0.4 * min(1, abs(e))) * speed_k
        if self.dodge_dir and abs(e) > 0.3 and ((d is not None and d < DODGE_CM) or in_path):
            vy = 0.0                                                   # step sideways first
        if self.dodge_dir and abs(e) < 0.2 and d is not None and d < DODGE_CM * 0.8:
            if not getattr(self, "tried_other", False):                # this side is blocked: try the other side once
                self.tried_other, self.dodge_dir = True, -self.dodge_dir
                return 0.0, 0.0, 0.0, "obstacle - this side is blocked, trying the other side"
            self.out = (0.0, 0.0, 0.0)                                 # both sides blocked
            return 0.0, 0.0, 0.0, "blocked - no room to pass, waiting"

        return (*self._smooth((vx, vy, w)), status)

    # ------------------------------------------------------------------ main
    def step(self, res, tele, now, mode):
        if mode == "lane":
            return self._follow(res, BASE_SPEED, now, True, tele)
        return self._park_step(res, tele, now)

    def _park_step(self, res, tele, now):
        st = self.park
        if st == "search":
            slot = find_slot(res)
            if slot and (self.slot_side in (None, slot["side"])):
                self.slot_seen += 1; self.slot_side = slot["side"]; self.slot = slot
            else:
                self.slot_seen = max(0, self.slot_seen - 1)
                if self.slot_seen == 0:
                    self.slot_side = None
            if self.slot_seen >= SLOT_CONFIRM:
                self.park, self.park_t = "approach", now
            vx, vy, w, s = self._follow(res, PARK_SPEED, now, False, tele)
            return vx, vy, w, "parking: looking for a slot" + (" (" + ("left" if self.slot_side == "L" else "right") + "?)" if self.slot_side else "")
        if st == "approach":
            # keep going until the slot's far edge has left the camera view: the slot is then
            # roughly beside the car. Turning to face it, the camera sees its side lines again
            # and the car slides sideways to centre on them, so no distances are needed.
            slot = find_slot(res)
            if slot and slot["side"] == self.slot_side:
                self.slot, self.slot_gone = slot, 0
            else:
                self.slot_gone += 1
            if self.slot_gone >= SLOT_GONE:
                self.park, self.park_t = "rotate", now
                self.look = "down"                                     # tilt the camera down to see close to the car
                self.out = (0.0, 0.0, 0.0)
                self.want_vision_reset = True
                return 0.0, 0.0, 0.0, "parking: turning to face the slot"
            vx, vy, w, s = self._follow(res, PARK_SPEED, now, False, tele)
            return vx, vy, w, "parking: slot on the " + ("left" if self.slot_side == "L" else "right") + " - approaching"
        if st == "rotate":
            # turn until the lane line in front looks horizontal: that is exactly 90 degrees
            t = now - self.park_t
            wdir = -1 if self.slot_side == "L" else 1
            cl = cross_line(res)
            if t > ROT_MIN_S and cl is not None and abs(cl[0]) < 6:
                self.park, self.park_t, self.align_ok = "align", now, 0
                self.line_y, self.line_ang, self.align_sub = cl[1], cl[0], "start"   # lock onto this line
                self.out = (0.0, 0.0, 0.0)
                return 0.0, 0.0, 0.0, "parking: facing the slot side"
            if t > ROT_90_S and cl is None:                       # nothing to square up on: trust the timing
                self.park, self.park_t, self.align_ok = "align", now, 0
                self.line_y, self.align_sub = None, "start"
                self.out = (0.0, 0.0, 0.0)
                return 0.0, 0.0, 0.0, "parking: turned (by timing)"
            if t > ROT_MAX_S:
                self.park = "failed"
            slow = 0.5 if (cl is not None and abs(cl[0]) < 20 and t > ROT_MIN_S) else 1.0
            return 0.0, 0.0, ROT_W * wdir * slow, "parking: turning to face the slot"
        if st == "align":
            # slide along the (now side-on) lane line and watch the image centre:
            # line there -> no line (one edge of the opening) -> line again (other edge),
            # then slide back half that time = centred on the opening. No distances needed.
            t = now - self.park_t
            search = -1 if self.slot_side == "R" else 1          # the opening is the way we were driving
            cl = cross_line(res)
            w_corr = 0.0
            if cl is not None and self.line_y is None and abs(cl[0]) < 12:
                self.line_y = cl[1]
            if cl is not None and self.line_y is not None and abs(cl[1] - self.line_y) < 15 and abs(cl[0]) < 12:
                self.line_y = 0.8 * self.line_y + 0.2 * cl[1]                  # same line as before: follow it
                w_corr = clip(math.radians(cl[0]) * 1.0, 0.15)                 # gently stay square to it
            ly = self.line_y
            covered = None
            if ly is not None:
                band = res.mask[max(0, int(ly) - 8): int(ly) + 9, int(res.w * 0.45): int(res.w * 0.55)]
                covered = bool((band > 0).mean() > 0.3)
            sub = getattr(self, "align_sub", "start")
            if t > ALIGN_MAX_S * 4 or covered is None and t > ALIGN_MAX_S:
                self.park = "failed"
                return 0.0, 0.0, 0.0, "parking failed - lost the lane line"
            if sub == "start":
                self.align_sub = "seek" if covered else "unwind"
                sub = self.align_sub
            if sub == "unwind":                                     # began over the opening: back out of it first
                if covered:
                    self.align_sub = "seek"
                return -search * 0.4, 0.0, w_corr, "parking: finding the edge of the opening"
            if sub == "seek":
                if covered is False:
                    self.align_sub, self.t_edge1 = "cross", now
                return search * 0.4, 0.0, w_corr, "parking: sliding to the slot opening"
            if sub == "cross":
                if covered:
                    self.align_sub, self.back_until = "back", now + (now - self.t_edge1) / 2
                return search * 0.4, 0.0, w_corr, "parking: measuring the slot opening"
            if sub == "back":
                if now >= self.back_until:
                    self.park, self.park_t = "enter", now
                    self.look = "lane"
                    self.out = (0.0, 0.0, 0.0)
                    self.want_vision_reset = True
                    return 0.0, 0.0, 0.0, "parking: centred on the slot"
                return -search * 0.4, 0.0, w_corr, "parking: centring on the slot"
        if st == "enter":
            t = now - self.park_t
            line = (tele or {}).get("line") or [0, 0, 0]
            d = (tele or {}).get("dist")
            if t > ENTER_MIN_S and (sum(line) >= 2 or line[1] == 1) or (d is not None and d < STOP_WALL_CM) or t > ENTER_MAX_S:
                self.park = "done"
                return 0.0, 0.0, 0.0, "parked"
            if res.offset is None:
                return 0.0, ENTER_SPEED * 0.6, 0.0, "parking: driving in"
            vx, vy, w, s = self._follow(res, ENTER_SPEED, now, False, tele)
            return vx, vy, w, "parking: driving in"
        if st == "done":
            return 0.0, 0.0, 0.0, "parked"
        return 0.0, 0.0, 0.0, "parking failed - no slot lines after turning (press PARK to retry)"
