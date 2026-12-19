"""lane_vision.py - adaptive lane + parking-slot detection for the IRIS-CV1 camera.

Nothing here is tuned to one track:
- "Line" = anything that stands out from the floor around it. The floor is estimated
  locally in every frame (a wide median of the image), so black-on-white, white-on-dark,
  coloured tape and gradual lighting changes all work.
- The lane width is measured live (and remembered for when only one line is visible).
- Lines are traced bottom-up and fitted with a curve, so straight and curved lanes work.

Coordinates: image x to the right, y down. The camera sits on the car's centre line,
so the image centre column is "straight ahead of the car".
"""
from dataclasses import dataclass, field
import math

import cv2
import numpy as np

ROI_TOP = 0.30          # ignore the top 30% of the image (horizon, walls)
LOOK = 0.40             # look-ahead row, as a fraction of the way up the ROI
MIN_CONTRAST = 28       # weakest "stands out from the floor" accepted (0..255 scale)


@dataclass
class LaneResult:
    w: int
    h: int
    y0: int                       # top of the region of interest
    y_near: int
    y_look: int
    mask: np.ndarray              # full-size uint8 mask (0/255) of "not floor" pixels
    fits: dict = field(default_factory=dict)      # "L"/"R" -> poly coeffs x = f(y)
    pts: dict = field(default_factory=dict)       # "L"/"R" -> Nx2 (y, x) points used
    n_lines: int = 0
    c_near: float = None          # lane centre x at the near row
    c_look: float = None          # lane centre x at the look-ahead row
    width_near: float = None
    offset: float = None          # (lane centre - car centre) / half lane width; + = lane is to the right
    heading: float = None         # radians; + = lane bends / points to the right
    estimated: bool = False       # True if a centre came from one line + remembered width
    line_mask: np.ndarray = None  # only the long, thin shapes (lane lines)
    wn: float = None              # remembered lane width at the near / look rows (px)
    wl: float = None
    obstacles: list = field(default_factory=list)  # compact blobs: (x, y, w, h) in image px


def _runs(row):
    """start/end (exclusive) of True runs in a 1-D bool array"""
    d = np.diff(np.concatenate(([0], row.view(np.int8), [0])))
    return np.flatnonzero(d == 1), np.flatnonzero(d == -1)


def x_at(fit, y):
    return float(np.polyval(fit, y))


class LaneVision:
    def __init__(self):
        self.ref = None           # lane centre at the near row in the previous frame
        self.prev = {"L": None, "R": None}
        self.wn = None            # remembered lane width at near row (px)
        self.wl = None            # remembered lane width at look row (px)

    def reset(self, ref=None):
        self.__init__()
        self.ref = ref

    # ---------------------------------------------------------------- mask
    def make_mask(self, bgr):
        h, w = bgr.shape[:2]
        y0 = int(h * ROI_TOP)
        roi = cv2.GaussianBlur(bgr, (3, 3), 0)          # whole frame (slots can show up near the top)
        lab = cv2.cvtColor(roi, cv2.COLOR_BGR2LAB)
        sw, sh = max(16, w // 4), max(12, h // 4)
        small = cv2.resize(lab, (sw, sh), interpolation=cv2.INTER_AREA)
        k = max(5, (sw // 4) | 1)                                    # ~1/4 of the width: wider than any tape
        bg = cv2.resize(cv2.medianBlur(small, k), (w, h), interpolation=cv2.INTER_LINEAR)
        d = lab.astype(np.int16) - bg.astype(np.int16)
        dist = np.sqrt(d[..., 0].astype(np.float32) ** 2 + (2.0 * d[..., 1]) ** 2 + (2.0 * d[..., 2]) ** 2)
        d8 = np.clip(dist, 0, 255).astype(np.uint8)
        otsu, _ = cv2.threshold(d8, 0, 255, cv2.THRESH_BINARY + cv2.THRESH_OTSU)
        _, m = cv2.threshold(d8, max(MIN_CONTRAST, otsu), 255, cv2.THRESH_BINARY)
        m = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
        m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
        return m, y0

    def split(self, mask, y0):
        """Compact, filled blobs are objects (obstacles, boxes, feet); everything else is tape."""
        h, w = mask.shape
        top = y0
        y0 = 0                       # objects: search the whole frame (they stick up into the top of the view)
        roi = mask
        n, lab, st, _ = cv2.connectedComponentsWithStats(roi, connectivity=8)
        keep = np.zeros(n, np.uint8)
        obst = []
        dt = None
        for i in range(1, n):
            x, y, bw, bh, area = st[i]
            if area < 12:
                continue
            if area >= 0.003 * roi.size and bw < 0.7 * w:
                ys, xs = np.nonzero(lab[y:y + bh, x:x + bw] == i)
                (cx, cy), (rw, rh), _ = cv2.minAreaRect(np.stack([xs, ys], 1).astype(np.float32))
                short, long = sorted((max(rw, 1), max(rh, 1)))
                if dt is None:
                    dt = cv2.distanceTransform(roi, cv2.DIST_L2, 3)
                thick = 2 * float(dt[y + ys, x + xs].max())
                _, lane_w = self._expected("L", y + bh - 1, w / 2, h, top)
                lane_w = lane_w or 0.62 * w
                # an object is compact (not a strip), solid (not an L or a hollow outline)
                # and big compared with the lane at that distance; tape pieces fail one of these
                if long / short <= 3.5 and thick >= 0.6 * short and short >= 0.12 * lane_w:
                    obst.append((int(x), int(y + y0), int(bw), int(bh)))
                    continue
            keep[i] = 255                                               # tape (lines, corners, L-joins, pieces)
        line = keep[lab]
        line[:top] = 0
        return line, obst

    def _expected(self, side, y, ref, h, y0):
        """where a line should be at row y, from the remembered lane width (None if unknown)"""
        if self.wn is None or self.wl is None:
            return None, None
        y_near, y_look = h - 1, int(h - 1 - LOOK * (h - y0))
        wy = self.wn + (self.wl - self.wn) * (y_near - y) / max(1, y_near - y_look)
        wy = max(wy, 0.2 * self.wl)
        return (ref - wy / 2 if side == "L" else ref + wy / 2), wy

    # ---------------------------------------------------------------- lines
    def _candidates(self, mask, y0):
        h, w = mask.shape
        step = max(3, h // 60)
        max_run = 0.22 * w
        rows = []
        for y in range(h - 2, y0, -step):
            s, e = _runs(mask[y] > 0)
            ok = [(a + b - 1) / 2 for a, b in zip(s, e) if 2 <= b - a <= max_run]
            rows.append((y, np.array(ok, float)))
        return rows

    def _trace(self, rows, side, ref, w, roi_h, h=None, y0=None):
        prev = self.prev[side]
        tol0 = 0.10 * w
        pts, miss, x_pred, slope = [], 0, None, 0.0
        for y, xs in rows:
            if x_pred is None:              # find the starting point near the bottom
                if prev is not None:
                    guess = x_at(prev, y)
                    if len(xs):
                        j = int(np.argmin(np.abs(xs - guess)))
                        if abs(xs[j] - guess) < 0.12 * w and ((xs[j] < ref) if side == "L" else (xs[j] > ref)):
                            x_pred = xs[j]; pts.append((y, xs[j])); continue
                sel = xs[xs < ref] if side == "L" else xs[xs > ref]
                exp, wy = self._expected(side, y, ref, h, y0) if h else (None, None)
                if exp is not None and len(sel):                      # must be roughly one lane-width apart
                    sel = sel[np.abs(sel - exp) < 0.35 * wy]
                if len(sel):
                    if exp is not None:
                        x = sel[int(np.argmin(np.abs(sel - exp)))]
                    else:
                        x = sel.max() if side == "L" else sel.min()   # innermost line on that side
                    x_pred = x; pts.append((y, x))
                elif pts == [] and (rows[0][0] - y) > 0.75 * roi_h:
                    break                      # lines may only enter the view higher up (wide lane)
                continue
            if len(xs):
                j = int(np.argmin(np.abs(xs - x_pred)))
                if abs(xs[j] - x_pred) <= tol0 + abs(slope) * 3:
                    if len(pts) >= 1:
                        dy = pts[-1][0] - y
                        if dy:
                            slope = 0.6 * slope + 0.4 * (xs[j] - pts[-1][1]) / dy
                    pts.append((y, xs[j])); miss = 0
                    x_pred = xs[j]
                    continue
            miss += 1
            if miss > 6:
                break
            if pts:
                x_pred = pts[-1][1] + slope * (pts[-1][0] - y)
        if len(pts) < 4:
            return None, None
        p = np.array(pts)
        span = p[:, 0].max() - p[:, 0].min()
        if span < 0.18 * roi_h:
            return None, None
        deg = 2 if (len(p) >= 8 and span > 0.4 * roi_h) else 1
        fit = np.polyfit(p[:, 0], p[:, 1], deg)
        r = p[:, 1] - np.polyval(fit, p[:, 0])
        keep = np.abs(r) <= max(4.0, 2.5 * r.std())
        if keep.sum() >= 4 and not keep.all():
            p = p[keep]
            fit = np.polyfit(p[:, 0], p[:, 1], deg if len(p) >= 6 else 1)
        return fit, p

    # ---------------------------------------------------------------- main
    def process(self, bgr):
        h, w = bgr.shape[:2]
        mask, y0 = self.make_mask(bgr)
        line_mask, obstacles = self.split(mask, y0)
        line_mask_full = self.split(mask, int(h * 0.06))[0]
        roi_h = h - y0
        y_near, y_look = h - 1, int(h - 1 - LOOK * roi_h)
        ref = self.ref if self.ref is not None else w / 2
        rows = self._candidates(line_mask, y0)
        res = LaneResult(w=w, h=h, y0=y0, y_near=y_near, y_look=y_look, mask=mask,
                         line_mask=line_mask, obstacles=obstacles)
        for side in ("L", "R"):
            fit, p = self._trace(rows, side, ref, w, roi_h, h, y0)
            if fit is not None:
                res.fits[side], res.pts[side] = fit, p
        if not res.fits:
            # nothing in the usual band: a wide lane or a steep camera can put the lines
            # only near the top of the view, so look higher before giving up
            y_hi = int(h * 0.06)
            rows_hi = self._candidates(line_mask_full, y_hi)
            for side in ("L", "R"):
                fit, p = self._trace(rows_hi, side, ref, w, h - y_hi, h, y_hi)
                if fit is not None:
                    res.fits[side], res.pts[side] = fit, p
        if len(res.fits) == 1 and self.wn is None:
            # no lane width learned yet and one line near the car: the other may only show up further away (at an angle,
            # wide lane): find it higher up and extend it down, so the width is measured, not guessed
            have = next(iter(res.fits)); miss = "L" if have == "R" else "R"
            y_hi = int(h * 0.06)
            fit, p = self._trace(self._candidates(line_mask_full, y_hi), miss, ref, w, h - y_hi, h, y_hi)
            if fit is not None:
                if p[:, 0].max() < y0 + 0.3 * roi_h:              # only seen far away: extend it as a straight line
                    fit = np.polyfit(p[:, 0], p[:, 1], 1)
                yt = int(p[:, 0].min())
                L_, R_ = (fit, res.fits[have]) if miss == "L" else (res.fits[have], fit)
                if all(x_at(R_, y) - x_at(L_, y) > 0.08 * w for y in (y_near, y_look, yt)):
                    res.fits[miss], res.pts[miss] = fit, p
        if "L" in res.fits and "R" in res.fits:
            gapn = x_at(res.fits["R"], y_near) - x_at(res.fits["L"], y_near)
            gapl = x_at(res.fits["R"], y_look) - x_at(res.fits["L"], y_look)
            if gapn < 0.12 * w or gapl < 0.06 * w:
                weak = "L" if len(res.pts["L"]) < len(res.pts["R"]) else "R"
                res.fits.pop(weak); res.pts.pop(weak)
        res.n_lines = len(res.fits)
        res.wn, res.wl = self.wn, self.wl
        L, R = res.fits.get("L"), res.fits.get("R")
        if L is not None and R is not None:
            wn = x_at(R, y_near) - x_at(L, y_near)
            wl = x_at(R, y_look) - x_at(L, y_look)
            self.wn = wn if self.wn is None else 0.7 * self.wn + 0.3 * wn
            self.wl = wl if self.wl is None else 0.7 * self.wl + 0.3 * wl
            res.c_near = (x_at(L, y_near) + x_at(R, y_near)) / 2
            res.c_look = (x_at(L, y_look) + x_at(R, y_look)) / 2
        elif L is not None or R is not None:
            wn = self.wn or 0.62 * w
            wl = self.wl or 0.42 * w
            f, sgn = (L, 1) if L is not None else (R, -1)
            res.c_near = x_at(f, y_near) + sgn * wn / 2
            res.c_look = x_at(f, y_look) + sgn * wl / 2
            res.estimated = True
        if res.c_near is not None:
            res.width_near = self.wn or 0.62 * w
            res.offset = (res.c_near - w / 2) / (res.width_near / 2)
            res.heading = math.atan2(res.c_look - res.c_near, y_near - y_look)
            self.ref = float(np.clip(res.c_near, 0.1 * w, 0.9 * w))
        self.prev = {"L": L, "R": R}
        return res


# -------------------------------------------------------------- parking slots
def find_slot(res, min_len_frac=0.18):
    """Look for a parking slot opening off the lane: two tape 'stubs' leaving the
    left or right lane line sideways, with the lane line missing between them.
    Returns {"side","y_far","y_near","y_mid"} or None."""
    m, w, h = res.mask, res.w, res.h
    best = None
    for side in ("L", "R"):
        fit = res.fits.get(side)
        other = res.fits.get("R" if side == "L" else "L")
        if fit is None and other is not None and res.wn and res.wl:
            # the slot side's line is hidden/broken: put it one lane-width from the other line
            yn, yl = res.y_near, res.y_look
            sgn = -1 if side == "L" else 1
            ys = np.array([yn, yl], float)
            xs = np.array([x_at(other, yn) + sgn * res.wn, x_at(other, yl) + sgn * res.wl])
            fit = np.polyfit(ys, xs, 1)
        if fit is None:
            continue
        stub_rows = []
        for y in range(2, h - 2, 2):
            x = x_at(fit, y)
            if not (-0.05 * w < x < 1.05 * w):
                continue
            ins = (int(x + 6), int(x + 0.12 * w)) if side == "L" else (int(x - 0.12 * w), int(x - 6))
            ins = (max(0, ins[0]), min(w, ins[1]))
            if ins[1] - ins[0] > 4 and (m[y, ins[0]:ins[1]] > 0).mean() > 0.5:
                continue                        # tape on the inside too: a line across the lane, not a stub
            if side == "L":
                a, b = int(max(0, x - 0.30 * w)), int(x - 4)
            else:
                a, b = int(x + 4), int(min(w, x + 0.30 * w))
            if b - a < 6:                       # line is at / past the image edge here
                continue
            seg = m[y, a:b] > 0
            reaches_edge = (a == 0) if side == "L" else (b >= w - 1)
            if seg.mean() > 0.8 and (reaches_edge or b - a >= min_len_frac * w):
                stub_rows.append(y)
        if len(stub_rows) < 2:
            continue
        stubs, cur = [], [stub_rows[0]]                    # group consecutive rows into stubs
        for y in stub_rows[1:]:
            if y - cur[-1] <= 6:
                cur.append(y)
            else:
                stubs.append(cur); cur = [y]
        stubs.append(cur)
        def open_between(y_a, y_b):
            ys = range(int(y_a), int(y_b), 2)
            on = [m[y, int(x_at(fit, y))] > 0 for y in ys if 0 <= x_at(fit, y) < w]
            return len(on) >= 4 and np.mean(on) < 0.35
        for i, st in enumerate(stubs):
            ys_ = (min(st), max(st))
            nxt = stubs[i + 1] if i + 1 < len(stubs) else None
            cand = None
            if nxt and min(nxt) - max(st) >= 10 and open_between(max(st) + 3, min(nxt) - 2):
                cand = (int(np.mean(st)), int(np.mean(nxt)))           # both edges in view
            elif nxt is None and open_between(max(st) + 3, min(h - 2, max(st) + 0.25 * h)):
                cand = (int(np.mean(st)), h - 1)                       # far edge seen, opening runs off the bottom
            elif i == 0 and ys_[0] > 0.12 * h and open_between(max(2, ys_[0] - 0.25 * h), ys_[0] - 3):
                cand = (2, int(np.mean(st)))                           # near edge seen, opening runs off the top
            if cand:
                c = {"side": side, "y_far": cand[0], "y_near": cand[1], "y_mid": (cand[0] + cand[1]) / 2}
                if best is None or c["y_mid"] > best["y_mid"]:
                    best = c
    return best


# -------------------------------------------------------------- drawing
def draw(frame, res, info=None, slot=None, target_off=0.0):
    """Annotated view: detected 'line' pixels, both lane lines, centre line, centre dot."""
    out = frame.copy()
    h, w = res.h, res.w
    tint = np.zeros_like(out); tint[res.mask > 0] = (255, 0, 255)
    out = cv2.addWeighted(out, 1.0, tint, 0.35, 0)
    cv2.line(out, (0, res.y0), (w, res.y0), (90, 90, 90), 1)
    cols = {"L": (0, 220, 255), "R": (255, 200, 0)}
    for side, fit in res.fits.items():
        p = res.pts.get(side)
        top = min(res.y0, int(p[:, 0].min())) if p is not None and len(p) else res.y0   # all of the line that was seen
        ys = np.arange(top, h)
        pts = np.stack([np.polyval(fit, ys), ys], 1).astype(np.int32)
        cv2.polylines(out, [pts], False, cols[side], 3)
    if res.c_near is not None:
        c_near, c_look = int(res.c_near), int(res.c_look)
        cv2.line(out, (c_near, res.y_near), (c_look, res.y_look), (0, 255, 0), 2)
        cv2.circle(out, (c_look, res.y_look), 7, (0, 255, 0), -1)          # where the lane goes
        cv2.circle(out, (c_near, res.y_near - 6), 9, (0, 255, 0), 2)
        if target_off:
            tx = int(res.c_near - target_off * res.width_near / 2)
            cv2.circle(out, (tx, res.y_near - 6), 7, (0, 140, 255), -1)      # dodge target
    for (ox, oy, ow, oh) in res.obstacles:
        cv2.rectangle(out, (ox, oy), (ox + ow, oy + oh), (0, 0, 255), 2)
        cv2.putText(out, "OBJECT", (ox, max(10, oy - 4)), cv2.FONT_HERSHEY_SIMPLEX, 0.4, (0, 0, 255), 1)
    cv2.line(out, (w // 2, h - 22), (w // 2, h - 1), (255, 255, 255), 2)   # car centre
    if slot:
        sx = 4 if slot["side"] == "L" else w - 64
        cv2.rectangle(out, (sx, slot["y_far"]), (sx + 60, slot["y_near"]), (0, 165, 255), 2)
        cv2.putText(out, "SLOT", (sx + 6, slot["y_far"] + 16), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (0, 165, 255), 1)
    if info:
        for i, t in enumerate(info):
            cv2.putText(out, t, (6, 16 + 16 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (0, 0, 0), 3)
            cv2.putText(out, t, (6, 16 + 16 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (255, 255, 255), 1)
    return out


# -------------------------------------------------------------- parking helpers
def cross_line(res, min_cover=0.25):
    """The lane line seen side-on (after turning to face a slot): the most-filled, roughly
    horizontal band in the lower part of the view. Returns (angle_deg, y) or None.
    angle 0 = perfectly horizontal (the car is square to it)."""
    m, w, h = res.mask, res.w, res.h
    y_from = int(h * 0.35)
    sub = m[y_from:]
    lines = cv2.HoughLinesP(sub, 1, np.pi / 180, threshold=int(0.15 * w), minLineLength=int(0.2 * w), maxLineGap=int(0.05 * w))
    if lines is None:
        return None
    best, best_len = None, 0
    for x1, y1, x2, y2 in lines[:, 0]:
        ang = math.degrees(math.atan2(y2 - y1, x2 - x1))
        ang = (ang + 90) % 180 - 90
        ln = math.hypot(x2 - x1, y2 - y1)
        if abs(ang) < 35 and ln > best_len:
            best, best_len = (ang, (y1 + y2) / 2 + y_from), ln
    if best is None or best_len < min_cover * w:
        return None
    return best


def find_opening(res, line_y):
    """Along a side-on lane line at row line_y, find the gap that is a slot entrance.
    Returns (centre_x or None, open_left, open_right): open_left/right = the line stops
    short of that image edge (the opening is probably just off-screen that way)."""
    m, w = res.mask, res.w
    band = m[max(0, int(line_y) - 6): int(line_y) + 7]
    cov = (band > 0).any(0).astype(np.int8)
    xs = np.flatnonzero(cov)
    if len(xs) < 0.1 * w:
        return None, False, False
    s, e = _runs(cov == 0)
    gaps = [(a, b) for a, b in zip(s, e) if a > 0 and b < w and b - a >= 0.08 * w]
    open_left = xs[0] > 0.12 * w
    open_right = xs[-1] < 0.88 * w
    if gaps:
        a, b = max(gaps, key=lambda g: g[1] - g[0])
        return (a + b) / 2, open_left, open_right
    return None, open_left, open_right
