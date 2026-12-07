#!/usr/bin/env python3
"""Turns the gallery's pictures into SVG line drawings for the Etch A Sketch (REQ-CHAT-20261205-016).

The device draws one continuous line with a stylus about 0.4 mm wide (1.6 drawing
units of 0.256 mm; the picture fills 519 x 348 units inside a 20-unit margin). A
picture is therefore drawn as lines, and this tool decides on the PC, with time to
measure, which lines:

  ink    for ink drawings (most of the gallery). The picture is made black and white
         (threshold); ink thinner than `thick` drawing units becomes centre lines (the
         ink is thinned to a one-pixel skeleton, traced into strokes, short spurs
         removed, smoothed and simplified); thicker ink becomes its outline and is
         filled with hatching `spacing` units apart, crossed by a second layer where
         the picture is darkest. Thin ink drawn as an outline would come out as two
         lines (the "double-line" problem of outline tracers such as potrace), and a
         black area drawn as an outline alone would come out hollow.
  tone   for photographs and smooth shading: lines from an extended difference of
         Gaussians (XDoG, Winnemoeller et al. 2012, which gives cleaner, more
         drawing-like lines than Canny) as centre lines, and the tones as layers of
         hatching (each layer where the picture is darker than its level, at its own
         angle).

Every candidate is drawn through the device's own pipeline (sot-art-lab score-svg:
the same SVG reader, planner, joins, margin and limits as the device), rendered as
the stylus leaves it and measured against the original:

  precision   share of the drawn line lying within 0.5 mm of the picture's ink
  recall      share of the picture's ink lying within 0.5 mm of a drawn line
              (the picture's ink: every 0.25 mm cell where any part of a line is at
              least half dark, so hairlines count as lines)
  chamfer_mm  mean distance between the two, both ways (mm on the toy)
  tone        how well the light and dark match at arm's length (art_lab)
  structure   how well the features match at their own scale (art_lab)

and the search keeps, per picture, the candidate with the best accuracy
(100 x (0.6 F1 of precision and recall + 0.2 tone + 0.2 structure)), less a penalty
for drawings over --minutes. The lines being where they belong weighs most: the
stylus draws one width of line (0.4 mm), so a drawing of fine hairlines is always
darker than its original, and tone alone would prefer leaving lines out. The chosen SVGs go to examples/gallery/svg/<id>.svg
(their parameters and measures to examples/gallery/svg/measures.tsv), and
build/vectorize/compare/ gets a side-by-side page: the original, the SVG as drawn,
and the device's best raster look of the same picture, with their measures.

    python3 tools/vectorize/vectorize.py                       # the owner's pictures (catalog kind "raster")
    python3 tools/vectorize/vectorize.py --ids cat,fern        # some
    python3 tools/vectorize/vectorize.py --rounds 3 --minutes 30
    python3 tools/vectorize/vectorize.py --reroute             # the chosen parameters again (after a change of the route)

Needs numpy, scipy, OpenCV (cv2) and Pillow, and build/debug/sot-art-lab.
"""
import argparse
import html
import json
import math
import os
import shutil
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

import cv2
import numpy as np
from PIL import Image, ImageOps

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CATALOG = os.path.join(ROOT, "examples", "gallery", "catalog.json")
LAB = os.environ.get("SOT_ART_LAB", os.path.join(ROOT, "build", "debug", "sot-art-lab"))
OUT_SVG = os.path.join(ROOT, "examples", "gallery", "svg")
WORK = os.path.join(ROOT, "build", "vectorize")

INNER = (519, 348)    # drawing units inside the margin (559 x 388, margin 20)
K = 2.0               # processing pixels per drawing unit
LINE = 1.6            # stylus line width, drawing units
MAX_SHAPE = 400       # points per <path>: the device holds 1,024 of one shape


# ---- pictures ---------------------------------------------------------------------
def load_gray(path):
    """The picture as darkness-free grey, 0 black .. 1 white, transparency over white."""
    im = ImageOps.exif_transpose(Image.open(path))
    if im.mode in ("RGBA", "LA", "P"):
        im = im.convert("RGBA")
        white = Image.new("RGBA", im.size, (255, 255, 255, 255))
        im = Image.alpha_composite(white, im)
    return np.asarray(im.convert("L"), dtype=np.float32) / 255.0


def fit(gray):
    """Scaled to K pixels per drawing unit of the area the drawing fills."""
    H, W = gray.shape
    s = min(INNER[0] * K / W, INNER[1] * K / H)
    w, h = max(1, round(W * s)), max(1, round(H * s))
    return cv2.resize(gray, (w, h), interpolation=cv2.INTER_AREA if s < 1 else cv2.INTER_CUBIC)


# ---- geometry ---------------------------------------------------------------------
def disk(r):
    r = max(1, int(round(r)))
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1, 2 * r + 1))


def remove_specks(mask, min_area):
    n, lab, stats, _ = cv2.connectedComponentsWithStats(mask.astype(np.uint8), connectivity=8)
    keep = np.zeros(n, bool)
    keep[1:] = stats[1:, cv2.CC_STAT_AREA] >= min_area
    return keep[lab]


def thin(mask):
    """Zhang-Suen thinning to a one-pixel, 8-connected skeleton."""
    img = np.pad(mask.astype(np.uint8), 1)
    while True:
        changed = False
        for step in (0, 1):
            P2, P3, P4 = img[:-2, 1:-1], img[:-2, 2:], img[1:-1, 2:]
            P5, P6, P7 = img[2:, 2:], img[2:, 1:-1], img[2:, :-2]
            P8, P9 = img[1:-1, :-2], img[:-2, :-2]
            C = img[1:-1, 1:-1]
            B = P2 + P3 + P4 + P5 + P6 + P7 + P8 + P9
            seq = (P2, P3, P4, P5, P6, P7, P8, P9, P2)
            A = sum(((seq[i] == 0) & (seq[i + 1] == 1)).astype(np.uint8) for i in range(8))
            if step == 0:
                m = ((P2 * P4 * P6) == 0) & ((P4 * P6 * P8) == 0)
            else:
                m = ((P2 * P4 * P8) == 0) & ((P2 * P6 * P8) == 0)
            rem = (C == 1) & (B >= 2) & (B <= 6) & (A == 1) & m
            if rem.any():
                C[rem] = 0
                changed = True
        if not changed:
            return img[1:-1, 1:-1].astype(bool)


NB = [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)]


def trace(skel, spur):
    """The skeleton as polylines between its ends and junctions (spurs shorter
    than `spur` pixels that end in nothing are dropped)."""
    ys, xs = np.nonzero(skel)
    if len(ys) == 0:
        return []
    idx = -np.ones(skel.shape, np.int64)
    idx[ys, xs] = np.arange(len(ys))
    H, W = skel.shape
    nbrs = []
    def on(yy, xx):
        return 0 <= yy < H and 0 <= xx < W and idx[yy, xx] >= 0

    for y, x in zip(ys.tolist(), xs.tolist()):
        lst = []
        for dy, dx in NB:
            yy, xx = y + dy, x + dx
            if not on(yy, xx):
                continue
            # A diagonal link is left out where the two pixels also meet through a
            # shared straight neighbour (a staircase step): kept, it would make
            # every step look like a junction.
            if dy and dx and (on(y, x + dx) or on(y + dy, x)):
                continue
            lst.append(int(idx[yy, xx]))
        nbrs.append(lst)
    deg = [len(n) for n in nbrs]
    used = set()

    def walk(a, b):
        path = [a, b]
        used.add((min(a, b), max(a, b)))
        prev, cur = a, b
        while deg[cur] == 2:
            nxt = None
            for c in nbrs[cur]:
                if c != prev and (min(cur, c), max(cur, c)) not in used:
                    nxt = c
                    break
            if nxt is None:
                break
            used.add((min(cur, nxt), max(cur, nxt)))
            path.append(nxt)
            prev, cur = cur, nxt
        return path

    strokes = []
    for p in range(len(ys)):
        if deg[p] == 2:
            continue
        for q in nbrs[p]:
            if (min(p, q), max(p, q)) not in used:
                strokes.append(walk(p, q))
    for p in range(len(ys)):   # closed loops: every pixel has two neighbours
        for q in nbrs[p]:
            if (min(p, q), max(p, q)) not in used:
                strokes.append(walk(p, q))
    out = []
    for s in strokes:
        a, b = s[0], s[-1]
        ends_free = deg[a] == 1 or deg[b] == 1
        ends_joined = deg[a] >= 3 or deg[b] >= 3
        if ends_free and ends_joined and len(s) < spur:
            continue   # a spur
        out.append(np.stack([xs[s], ys[s]], axis=1).astype(np.float32))
    return out


def smooth(pts, closed, passes=2):
    """A light moving average (ends kept) that removes the pixel staircase."""
    p = pts.astype(np.float32)
    if len(p) < 4:
        return p
    for _ in range(passes):
        if closed:
            p = (np.roll(p, 1, 0) + 2 * p + np.roll(p, -1, 0)) / 4
        else:
            q = p.copy()
            q[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
            p = q
    return p


def simplify(pts, eps, closed):
    if len(pts) < 3:
        return pts
    out = cv2.approxPolyDP(pts.reshape(-1, 1, 2).astype(np.float32), eps, closed).reshape(-1, 2)
    if closed and len(out) > 1:
        out = np.vstack([out, out[:1]])
    return out


def contours(mask, eps):
    cs, _ = cv2.findContours(mask.astype(np.uint8), cv2.RETR_LIST, cv2.CHAIN_APPROX_NONE)
    out = []
    for c in cs:
        p = c.reshape(-1, 2).astype(np.float32)
        if len(p) < 6:
            continue
        out.append(simplify(smooth(p, True), eps, True))
    return out


def hatch(mask, spacing, angle_deg, min_len=2.0):
    """Parallel lines `spacing` pixels apart across the mask, at `angle_deg`;
    neighbouring runs joined into a zigzag where the join stays inside the mask."""
    H, W = mask.shape
    t = math.radians(angle_deg)
    d = np.array([math.cos(t), math.sin(t)])
    n = np.array([-math.sin(t), math.cos(t)])
    corners = np.array([[0, 0], [W, 0], [0, H], [W, H]], float)
    pn, pd = corners @ n, corners @ d
    lines = []
    off = pn.min() + spacing / 2
    ts = np.arange(pd.min(), pd.max(), 0.5)
    while off < pn.max():
        x = off * n[0] + ts * d[0]
        y = off * n[1] + ts * d[1]
        xi, yi = np.round(x).astype(int), np.round(y).astype(int)
        ok = (xi >= 0) & (xi < W) & (yi >= 0) & (yi < H)
        inside = np.zeros(len(ts), bool)
        inside[ok] = mask[yi[ok], xi[ok]]
        runs = []
        edges = np.diff(np.concatenate([[0], inside.astype(np.int8), [0]]))
        for a, b in zip(np.nonzero(edges == 1)[0], np.nonzero(edges == -1)[0]):
            if (b - a) * 0.5 >= min_len:
                runs.append((np.array([x[a], y[a]]), np.array([x[b - 1], y[b - 1]])))
        lines.append(runs)
        off += spacing

    def inside_seg(p, q):
        m = max(2, int(np.hypot(*(q - p)) * 2))
        for s in np.linspace(0, 1, m):
            xx, yy = int(round(p[0] + (q[0] - p[0]) * s)), int(round(p[1] + (q[1] - p[1]) * s))
            if not (0 <= xx < W and 0 <= yy < H and mask[yy, xx]):
                return False
        return True

    strokes = []
    flip = False
    open_strokes = []   # (stroke points list, end point) continuing from the previous line
    for runs in lines:
        if flip:
            runs = [(b, a) for a, b in reversed(runs)]
        flip = not flip
        nxt = []
        taken = set()
        for pts in open_strokes:
            end = pts[-1]
            best, bd = None, None
            for i, (a, b) in enumerate(runs):
                if i in taken:
                    continue
                dd = np.hypot(*(a - end))
                if dd <= spacing * 2.5 and (bd is None or dd < bd) and inside_seg(end, a):
                    best, bd = i, dd
            if best is None:
                strokes.append(np.array(pts, np.float32))
            else:
                taken.add(best)
                pts.extend([runs[best][0], runs[best][1]])
                nxt.append(pts)
        for i, (a, b) in enumerate(runs):
            if i not in taken:
                nxt.append([a, b])
        open_strokes = nxt
    strokes.extend(np.array(p, np.float32) for p in open_strokes)
    return strokes


def xdog(gray, sigma, k=1.6, p=20.0, eps=0.75, phi=8.0):
    """Extended difference of Gaussians: 1 white .. 0 line."""
    g1 = cv2.GaussianBlur(gray, (0, 0), sigma)
    g2 = cv2.GaussianBlur(gray, (0, 0), sigma * k)
    d = (1 + p) * g1 - p * g2
    return np.where(d >= eps, 1.0, 1.0 + np.tanh(phi * (d - eps)))


# ---- methods ----------------------------------------------------------------------
def centerlines(mask, params):
    skel = thin(mask)
    lines = trace(skel, spur=params.get("spur", 6) * K)
    eps = params.get("eps", 0.3) * K
    out = []
    for p in lines:
        q = simplify(smooth(p, False), eps, False)
        if len(q) >= 2 and np.hypot(*(q[-1] - q[0])) + 1e-6 >= 0 and polylen(q) >= params.get("min_len", 0.8) * K:
            out.append(q)
    return out


def polylen(p):
    return float(np.sum(np.hypot(*np.diff(p, axis=0).T))) if len(p) > 1 else 0.0


def method_ink(gray, params):
    g = cv2.GaussianBlur(gray, (0, 0), 0.6)
    ink = g < params["threshold"]
    ink = remove_specks(ink, (params.get("speck", 0.6) * K) ** 2)
    # Every piece of ink gets its centre line: lines stay whole whatever their
    # width (cutting the thick parts out first broke lines of nearly the
    # limiting width into dashes).
    strokes = centerlines(ink, params)
    # Broad ink (wider than `thick`: the union of the disks of that size that fit
    # in it) also gets its outline, set in by half a stylus line so it lies on
    # the ink, and is filled with hatching.
    thick_r = params["thick"] * K / 2
    broad = cv2.morphologyEx(ink.astype(np.uint8), cv2.MORPH_OPEN, disk(thick_r)).astype(bool)
    broad = remove_specks(broad, (2 * params["thick"] * K) ** 2)
    inset = cv2.erode(broad.astype(np.uint8), disk(LINE * K / 2)).astype(bool)
    if not inset.any():
        return strokes
    strokes += contours(inset, params.get("eps", 0.3) * K)
    if params["spacing"] > 0:
        strokes += hatch(inset, params["spacing"] * K, params["angle"])
        if params.get("cross", 0) > 0:
            dark = cv2.GaussianBlur(gray, (0, 0), 2.0) < params["cross"]
            dark = cv2.erode((dark & inset).astype(np.uint8), disk(1)).astype(bool)
            strokes += hatch(dark, params["spacing"] * K, params["angle"] + 90)
    return strokes


def method_tone(gray, params):
    lines = xdog(gray, params["sigma"] * K)
    edge = lines < params["edge"]
    edge = remove_specks(edge, (params.get("speck", 1.0) * K) ** 2)
    strokes = centerlines(edge, params)
    blur = cv2.GaussianBlur(gray, (0, 0), params.get("tone_blur", 1.5) * K)
    for i, level in enumerate(params["levels"]):
        m = blur < level
        m = remove_specks(m, (params["spacing"] * K * 2) ** 2)
        strokes += hatch(m, params["spacing"] * K, params["angle"] + i * 60)
    return strokes


METHODS = {"ink": method_ink, "tone": method_tone}


# ---- the route ---------------------------------------------------------------------------
def ink_mask(gray):
    """Where a line may run unseen: the picture's dark parts, widened by half a stylus line."""
    dark = cv2.GaussianBlur(gray, (0, 0), 1.0) < 0.6
    return cv2.dilate(dark.astype(np.uint8), disk(LINE * K / 2)).astype(bool)


def paper(dark, a, b, samples=np.linspace(0.0, 1.0, 24)):
    """For straight joins a[i] -> b[i]: how much of each crosses bare paper, and its length."""
    a = np.atleast_2d(a).astype(np.float64)
    b = np.atleast_2d(b).astype(np.float64)
    H, W = dark.shape
    xs = a[:, 0:1] + (b[:, 0:1] - a[:, 0:1]) * samples
    ys = a[:, 1:2] + (b[:, 1:2] - a[:, 1:2]) * samples
    xi = np.clip(np.round(xs).astype(int), 0, W - 1)
    yi = np.clip(np.round(ys).astype(int), 0, H - 1)
    length = np.hypot(b[:, 0] - a[:, 0], b[:, 1] - a[:, 1])
    return (~dark[yi, xi]).mean(axis=1) * length, length


class Union:
    def __init__(self, n):
        self.p = np.arange(n)

    def find(self, a):
        p = self.p
        r = a
        while p[r] != r:
            r = p[r]
        while p[a] != r:
            p[a], a = r, p[a]
        return r

    def join(self, a, b):
        a, b = self.find(a), self.find(b)
        if a == b:
            return False
        self.p[b] = a
        return True


def densify(s, seg):
    out = [s[0]]
    for a, b in zip(s[:-1], s[1:]):
        m = int(math.ceil(np.hypot(*(b - a)) / seg)) - 1
        for j in range(1, m + 1):
            out.append(a + (b - a) * j / (m + 1))
        out.append(b)
    return np.array(out, np.float32)


def stroke_ink(strokes, shape):
    """Where the strokes are: a mask of the picture's size with every stroke drawn one pixel wide."""
    m = np.zeros(shape, np.uint8)
    for st in strokes:
        st = np.asarray(st, np.float32)
        if len(st) >= 2:
            cv2.polylines(m, [np.round(st).astype(np.int32).reshape(-1, 1, 2)], False, 1, 1)
        elif len(st) == 1:
            x, y = int(round(float(st[0][0]))), int(round(float(st[0][1])))
            if 0 <= y < shape[0] and 0 <= x < shape[1]:
                m[y, x] = 1
    return m.astype(bool)


def cut_at_contacts(strokes, eps=1.0):
    """Where strokes touch one another away from their ends (they cross, or one
    ends on the other, within `eps` pixels), a point is put into both, so the
    graph below has a node there and is connected wherever the ink is."""
    from scipy.spatial import cKDTree
    segs, owner, index = [], [], []
    for k, st in enumerate(strokes):
        for i in range(len(st) - 1):
            segs.append((st[i][0], st[i][1], st[i + 1][0], st[i + 1][1]))
            owner.append(k)
            index.append(i)
    if len(segs) < 2:
        return strokes
    S = np.asarray(segs, np.float64)
    owner = np.asarray(owner)
    index = np.asarray(index)
    mid = (S[:, :2] + S[:, 2:]) / 2
    half = np.hypot(S[:, 2] - S[:, 0], S[:, 3] - S[:, 1]) / 2
    pairs = cKDTree(mid).query_pairs(r=2 * float(half.max()) + eps, output_type="ndarray")
    if len(pairs) == 0:
        return strokes
    i, j = pairs[:, 0], pairs[:, 1]
    keep = (owner[i] != owner[j]) & (np.hypot(*(mid[i] - mid[j]).T) <= half[i] + half[j] + eps)
    i, j = i[keep], j[keep]
    # closest points of the two segments (clamped parameters)
    p0, p1, q0, q1 = S[i, :2], S[i, 2:], S[j, :2], S[j, 2:]
    d1, d2, r = p1 - p0, q1 - q0, p0 - q0
    a = (d1 * d1).sum(1)
    e = (d2 * d2).sum(1)
    f = (d2 * r).sum(1)
    c = (d1 * r).sum(1)
    bb = (d1 * d2).sum(1)
    den = a * e - bb * bb
    with np.errstate(divide="ignore", invalid="ignore"):
        sp = np.where(den > 1e-12, np.clip((bb * f - c * e) / den, 0, 1), 0.0)
        tp = np.where(e > 1e-12, (bb * sp + f) / e, 0.0)
        sp = np.where(tp < 0, np.where(a > 1e-12, np.clip(-c / a, 0, 1), 0.0), np.where(tp > 1, np.where(a > 1e-12, np.clip((bb - c) / a, 0, 1), 0.0), sp))
        tp = np.clip(tp, 0, 1)
    pa = p0 + d1 * sp[:, None]
    pb = q0 + d2 * tp[:, None]
    near = np.hypot(*(pa - pb).T) <= eps
    i, j, sp, tp, pa, pb = i[near], j[near], sp[near], tp[near], pa[near], pb[near]
    meet = (pa + pb) / 2
    # the points each stroke gets, at its segment and parameter
    add = {}
    for k_seg, t, m in zip(np.concatenate([i, j]).tolist(), np.concatenate([sp, tp]).tolist(), np.concatenate([meet, meet]).tolist()):
        add.setdefault(int(owner[k_seg]), []).append((int(index[k_seg]) + t, m))
    out = []
    for k, st in enumerate(strokes):
        if k not in add:
            out.append(st)
            continue
        pts = [(float(n), (float(p[0]), float(p[1]))) for n, p in enumerate(st)]
        pts += [(u, (m[0], m[1])) for u, m in add[k]]
        pts.sort(key=lambda x: x[0])
        line = [pts[0][1]]
        for _, q in pts[1:]:
            if abs(q[0] - line[-1][0]) > 1e-6 or abs(q[1] - line[-1][1]) > 1e-6:
                line.append(q)
        out.append(np.asarray(line, np.float32))
    return out


def route(strokes, gray, time_weight=0.05, seg=24.0, reach=1000.0, stats=None):
    """The strokes as ONE continuous line that never draws a new line over blank
    paper where ink connects (a route problem known as the Chinese postman
    problem; SOT-DRAW-002, REQ-CHAT-20261206-001: the stylus cannot lift):

      1. The strokes become a graph: cut where they touch one another (so it
         is connected wherever the ink is) and into pieces of at most `seg`
         pixels; the piece ends are its nodes (ends within a pixel are one).
      2. Parts no ink connects are joined by bridges over blank paper, the
         fewest and shortest (a minimum spanning tree; a bridge costs the
         blank paper it crosses, judged on the strokes' own ink, plus
         `time_weight` x its length).
      3. A line can cover every edge once only if at most two nodes have an odd
         number of edges. Odd nodes are paired, each pair by going back along
         drawn lines (a retrace), never by a new straight line: nearest first,
         within `reach`, then however far (the graph is connected).
      4. The result is walked as one Euler path (Hierholzer), from the end
         nearest the edge of the picture (the way in comes along the border).

    `stats` (a dict) gets the bridges' count and their blank paper in pixels."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components, dijkstra
    from scipy.spatial import cKDTree

    H, W = gray.shape
    strokes = [np.asarray(st, np.float32) for st in strokes if len(st) >= 2 and polylen(np.asarray(st, np.float32)) >= 1e-3]
    dark = stroke_ink(strokes, gray.shape)
    strokes = cut_at_contacts(strokes)
    # 1. the graph
    ends, polys = [], []
    for st in strokes:
        st = np.asarray(st, np.float32)
        if len(st) < 2 or polylen(st) < 1e-3:
            continue
        st = densify(st, seg)
        acc, start = 0.0, 0
        steps = np.hypot(*np.diff(st, axis=0).T)
        for i in range(1, len(st)):
            acc += steps[i - 1]
            if acc >= seg or i == len(st) - 1:
                polys.append(st[start:i + 1])
                ends.append(st[start])
                ends.append(st[i])
                start, acc = i, 0.0
    if not polys:
        return np.zeros((0, 2), np.float32)
    ends = np.array(ends, np.float64)
    u = Union(len(ends))
    for a, b in cKDTree(ends).query_pairs(r=1.0):
        u.join(a, b)
    roots = np.array([u.find(i) for i in range(len(ends))])
    uniq, node_of = np.unique(roots, return_inverse=True)
    N = len(uniq)
    pos = np.zeros((N, 2))
    np.add.at(pos, node_of, ends)
    pos /= np.bincount(node_of, minlength=N)[:, None]
    edges = []   # (u, v, polyline from u to v)
    for k, poly in enumerate(polys):
        edges.append((int(node_of[2 * k]), int(node_of[2 * k + 1]), poly))
    bridges = []

    def add_join(a, b):
        edges.append((a, b, np.array([pos[a], pos[b]], np.float32)))
        bridges.append((a, b))

    # 2. join the parts
    def components():
        ii = [e[0] for e in edges]
        jj = [e[1] for e in edges]
        g = coo_matrix((np.ones(len(ii)), (ii, jj)), shape=(N, N))
        return connected_components(g, directed=False)[1]

    comp = components()
    tree = cKDTree(pos)
    cu = Union(N)
    joins = []
    k = min(12, N)
    if k > 1:
        dist, idx = tree.query(pos, k=k)
        a_i = np.repeat(np.arange(N), k)
        b_i = idx.reshape(-1)
        ok = (b_i < N) & (comp[a_i] != comp[b_i])
        a_i, b_i = a_i[ok], b_i[ok]
        if len(a_i):
            pc, ln = paper(dark, pos[a_i], pos[b_i])
            cost = pc + time_weight * ln
            for c, a, b in sorted(zip(cost.tolist(), a_i.tolist(), b_i.tolist())):
                if cu.join(comp[a], comp[b]):
                    joins.append((a, b))
    groups = {}
    for a in range(N):
        groups.setdefault(cu.find(comp[a]), []).append(a)
    while len(groups) > 1:
        # the smallest remaining part, joined to its cheapest neighbour outside it
        key = min(groups, key=lambda g: len(groups[g]))
        mine = np.array(groups[key])
        best = None
        kk = 32
        while best is None:
            kq = min(kk, N)
            _, idx = tree.query(pos[mine], k=kq)
            idx = np.atleast_2d(idx)
            a_i = np.repeat(mine, idx.shape[1])
            b_i = idx.reshape(-1)
            ok = b_i < N
            a_i, b_i = a_i[ok], b_i[ok]
            other = np.array([cu.find(comp[b]) != key for b in b_i.tolist()], bool)
            a_i, b_i = a_i[other], b_i[other]
            if len(a_i):
                pc, ln = paper(dark, pos[a_i], pos[b_i])
                j = int(np.argmin(pc + time_weight * ln))
                best = (int(a_i[j]), int(b_i[j]))
            elif kq >= N:
                break
            kk *= 4
        if best is None:
            break
        a, b = best
        joins.append((a, b))
        ga, gb = key, cu.find(comp[b])
        cu.join(ga, gb)
        merged = groups.pop(ga) + groups.pop(gb)
        groups[cu.find(ga)] = merged
    for a, b in joins:
        add_join(a, b)
    if stats is not None:
        pc, _ = paper(dark, pos[[a for a, _ in bridges]], pos[[b for _, b in bridges]]) if bridges else (np.zeros(0), None)
        stats["bridges"] = int(np.count_nonzero(pc > 1e-9))
        stats["blank_px"] = float(pc.sum())

    # 3. pair the odd nodes, each pair by a retrace
    deg = np.zeros(N, int)
    for a, b, _ in edges:
        deg[a] += 1
        deg[b] += 1
    odd = np.nonzero(deg % 2)[0]
    best_edge = {}
    for e, (a, b, poly) in enumerate(edges):
        if a == b:
            continue
        key = (min(a, b), max(a, b))
        L = polylen(poly)
        if key not in best_edge or L < best_edge[key][1]:
            best_edge[key] = (e, L)
    ii = [k[0] for k in best_edge] + [k[1] for k in best_edge]
    jj = [k[1] for k in best_edge] + [k[0] for k in best_edge]
    ww = [v[1] + 1e-6 for v in best_edge.values()] * 2
    G = coo_matrix((ww, (ii, jj)), shape=(N, N)).tocsr()

    def candidates(nodes, limit, per=12):
        """(cost, a, b) for each node and its nearest partners among `nodes` along the lines."""
        out = []
        for i in range(0, len(nodes), 256):
            src = nodes[i:i + 256]
            d = dijkstra(G, indices=src, limit=limit)[:, nodes]
            d[np.arange(len(src)), np.arange(i, i + len(src))] = np.inf   # not itself
            k = min(per, d.shape[1] - 1)
            if k < 1:
                continue
            near = np.argpartition(d, k, axis=1)[:, :k]
            dist = np.take_along_axis(d, near, axis=1)
            ok = np.isfinite(dist)
            a_i = np.repeat(src, k).reshape(len(src), k)[ok]
            b_i = nodes[near[ok]]
            out += list(zip(dist[ok].tolist(), a_i.tolist(), b_i.tolist()))
        return out

    # Greedy matching, cheapest pairs first; the nodes left over are matched
    # again among themselves, first within `reach`, then however far.
    matched = {}
    todo = odd
    for rnd in range(64):
        if len(todo) < 2:
            break
        cands = candidates(todo, reach if rnd < 6 else np.inf)
        cands.sort()
        for c, a, b in cands:
            if a in matched or b in matched:
                continue
            matched[a] = matched[b] = (c, min(a, b), max(a, b))
        rest = np.array([a for a in todo.tolist() if a not in matched], dtype=todo.dtype)
        if len(rest) == len(todo) and rnd >= 6:
            raise RuntimeError("odd nodes left unpaired in a connected graph")
        todo = rest
    pairs = sorted({v for v in matched.values()}, reverse=True)
    # the dearest pair is left open: the line starts at one of its nodes and ends at the other
    opened = pairs[0][1:3] if pairs else None
    back = pairs[1:]
    if back:
        src = np.array(sorted({p[1] for p in back}))
        for i in range(0, len(src), 256):
            ss = src[i:i + 256]
            _, pred = dijkstra(G, indices=ss, return_predecessors=True)
            row_of = {a: r for r, a in enumerate(ss.tolist())}
            for c, a, b in back:
                if a not in row_of:
                    continue
                pr = pred[row_of[a]]
                cur = b
                while cur != a and cur >= 0:
                    prv = int(pr[cur])
                    e, _ = best_edge[(min(prv, cur), max(prv, cur))]
                    ea, eb, poly = edges[e]
                    edges.append((ea, eb, poly))   # drawn again
                    cur = prv
    # 4. the Euler path
    if opened is not None:
        a, b = opened
        da = min(pos[a][0], pos[a][1], W - pos[a][0], H - pos[a][1])
        db = min(pos[b][0], pos[b][1], W - pos[b][0], H - pos[b][1])
        start = a if da <= db else b
    else:
        start = int(np.argmin(np.minimum.reduce([pos[:, 0], pos[:, 1], W - pos[:, 0], H - pos[:, 1]])))
    adj = [[] for _ in range(N)]
    for e, (a, b, _) in enumerate(edges):
        adj[a].append(e)
        if b != a:
            adj[b].append(e)
    used = bytearray(len(edges))
    ptr = [0] * N
    stack = [(start, -1)]
    walk = []
    while stack:
        v, e_in = stack[-1]
        lst = adj[v]
        while ptr[v] < len(lst) and used[lst[ptr[v]]]:
            ptr[v] += 1
        if ptr[v] == len(lst):
            stack.pop()
            walk.append((v, e_in))
        else:
            e = lst[ptr[v]]
            used[e] = 1
            a, b, _ = edges[e]
            stack.append((b if a == v else a, e))
    walk.reverse()
    out = [pos[start].astype(np.float32)[None, :]]
    prev = start
    for v, e in walk[1:]:
        a, b, poly = edges[e]
        out.append(poly if a == prev else poly[::-1])
        prev = v
    line = np.vstack(out)
    keep = np.ones(len(line), bool)
    keep[1:] = np.any(np.abs(np.diff(line, axis=0)) > 1e-4, axis=1)
    line = line[keep]
    # the points the contacts and pieces put on straight runs, dropped (within 0.15 pixel)
    if len(line) > 2:
        line = cv2.approxPolyDP(line.reshape(-1, 1, 2).astype(np.float32), 0.15, False).reshape(-1, 2)
    return line


# ---- SVG ----------------------------------------------------------------------------
def write_svg(path, line, w, h, comment):
    """One continuous line, in pieces of at most MAX_SHAPE points that share
    their ends, to be drawn as written (data-sot-order)."""
    parts = []
    s = np.asarray(line)
    for i in range(0, max(len(s) - 1, 0), MAX_SHAPE - 1):
        chunk = s[i:i + MAX_SHAPE]
        if len(chunk) < 2:
            continue
        d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in chunk)
        parts.append(f'<path d="{d}"/>')
    width_px = LINE * K
    with open(path, "w") as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n')
        f.write(f"<!-- {comment} -->\n")
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" data-sot-order="as-written">\n')
        f.write(f'<g fill="none" stroke="#333" stroke-width="{width_px:.1f}" stroke-linecap="round" stroke-linejoin="round">\n')
        f.write("\n".join(parts))
        f.write("\n</g>\n</svg>\n")
    return len(parts)


# ---- candidates and measuring ---------------------------------------------------------
def make_candidate(job):
    pid, src, params, svg_path = job
    gray = fit(load_gray(src))
    strokes = METHODS[params["method"]](gray, params)
    st = {}
    line = route(strokes, gray, stats=st)
    h, w = gray.shape
    write_svg(svg_path, line, w, h, f"Sketch-O-Tron line drawing of {pid}, one continuous line; tools/vectorize/vectorize.py {json.dumps(params, sort_keys=True)}")
    return svg_path, len(strokes), st


def measure(jobs, work):
    """jobs: (svg, original, png or ''); returns {svg: row}."""
    lst = os.path.join(work, "jobs.tsv")
    with open(lst, "w") as f:
        for s, o, p in jobs:
            f.write(f"{s}\t{o}\t{p}\n")
    run = subprocess.run([LAB, "score-svg", "--jobs", lst], capture_output=True, text=True)
    if run.returncode != 0:
        raise SystemExit(f"sot-art-lab score-svg failed:\n{run.stderr}")
    lines = run.stdout.strip().split("\n")
    head = lines[0].split("\t")
    rows = {}
    for line in lines[1:]:
        r = dict(zip(head, line.split("\t")))
        rows[r["svg"]] = r
    return rows


def accuracy(r):
    p, rc = float(r["precision"]), float(r["recall"])
    f1 = 2 * p * rc / (p + rc) if p + rc > 0 else 0.0
    return 100 * (0.6 * f1 + 0.2 * float(r["tone"]) + 0.2 * float(r["structure"]))


def objective(r, cap):
    if r.get("ok") != "1":
        return -1e9
    over = max(0.0, float(r["minutes"]) - cap)
    return accuracy(r) - 0.5 * over


START = {
    "ink": {"method": "ink", "threshold": 0.5, "thick": 3.0, "spacing": 2.0, "angle": 45, "cross": 0.0, "eps": 0.3, "spur": 6, "speck": 0.6},
    "tone": {"method": "tone", "sigma": 0.8, "edge": 0.5, "levels": [0.35, 0.6], "spacing": 2.5, "angle": 45, "eps": 0.3, "spur": 6, "tone_blur": 1.5},
}
STEPS = {
    "threshold": [0.35, 0.45, 0.5, 0.55, 0.65, 0.75, 0.85],
    "thick": [2.0, 3.0, 4.5, 7.0, 12.0],
    "spacing": [1.6, 2.0, 2.6, 3.4, 4.5, 6.0],
    "angle": [45, -45, 0, 90, 30, -60],
    "cross": [0.0, 0.15, 0.3],
    "eps": [0.2, 0.3, 0.5],
    "sigma": [0.5, 0.8, 1.2, 1.8],
    "edge": [0.35, 0.5, 0.65],
    "levels": [[0.3], [0.35, 0.6], [0.25, 0.45, 0.65], [0.2, 0.4, 0.6, 0.8]],
}


def search(pictures, rounds, cap, work):
    """Per picture: both methods from their starting values, then a coordinate
    search from the better one: each round tries every value of every parameter
    around the best so far, all candidates of a round in parallel."""
    best = {pid: (None, None) for pid, _, _ in pictures}
    srcs = {pid: src for pid, src, _ in pictures}
    for rnd in range(rounds + 1):
        trials = []
        for pid, src, _ in pictures:
            if rnd == 0:
                trials += [(pid, src, dict(START[m])) for m in START]
                continue
            params = best[pid][0]
            for key, vals in STEPS.items():
                if key not in params:
                    continue
                for v in vals:
                    if v != params[key]:
                        t = dict(params)
                        t[key] = v
                        trials.append((pid, src, t))
        jobs = []
        for i, (pid, src, params) in enumerate(trials):
            d = os.path.join(work, pid)
            os.makedirs(d, exist_ok=True)
            jobs.append((pid, src, params, os.path.join(d, f"r{rnd}-{i}.svg")))
        with ProcessPoolExecutor(max_workers=os.cpu_count()) as ex:
            list(ex.map(make_candidate, jobs))
        rows = measure([(svg, srcs[pid], "") for pid, _, _, svg in jobs], work)
        improved = False
        for pid, src, params, svg in jobs:
            r = rows.get(svg)
            if r is None:
                continue
            o = objective(r, cap)
            if best[pid][1] is None or o > objective(best[pid][1], cap) + 0.05:
                best[pid] = (params, r)
                improved = True
        for pid, _, _, svg in jobs:   # candidates are not kept
            if os.path.exists(svg):
                os.remove(svg)
        done = [b for b in best.values() if b[1] is not None]
        print(f"round {rnd}: {len(trials)} candidates; mean accuracy {np.mean([accuracy(b[1]) for b in done]):.1f}", flush=True)
        if rnd > 0 and not improved:
            break
    return best


# ---- the comparison page ----------------------------------------------------------------
def device_looks(ids, work):
    """The device's eight looks of the same pictures, from the gallery bundle."""
    bundle = os.path.join(ROOT, "build", "gallery")
    refs = os.path.join(ROOT, "build", "gallery-analysis")
    renders = os.path.join(work, "looks")
    run = subprocess.run([LAB, "analyze", "--bundle", bundle, "--refs", refs, "--ids", ",".join(ids), "--renders", renders],
                         capture_output=True, text=True)
    if run.returncode != 0:
        raise SystemExit(f"sot-art-lab analyze failed (build the gallery first: tools/gallery/build_gallery.py):\n{run.stderr}")
    lines = run.stdout.strip().split("\n")
    head = lines[0].split("\t")
    out = {}
    for line in lines[1:]:
        r = dict(zip(head, line.split("\t")))
        if r["ok"] == "1":
            out.setdefault(r["id"], []).append(r)
    return out, renders


def page(pictures, chosen, looks, renders, work):
    d = os.path.join(work, "compare")
    if os.path.isdir(d):
        shutil.rmtree(d)
    os.makedirs(os.path.join(d, "img"))
    rows = []
    for pid, src, method in pictures:
        params, r = chosen[pid]
        # the original, framed like the drawing (whole, on paper)
        im = Image.fromarray((fit(load_gray(src)) * 255).astype(np.uint8))
        im.save(os.path.join(d, "img", f"{pid}-original.png"))
        shutil.copy(r["_png"], os.path.join(d, "img", f"{pid}-svg.png"))
        shutil.copy(os.path.join(OUT_SVG, f"{pid}.svg"), os.path.join(d, "img", f"{pid}.svg"))
        dev = max(looks.get(pid, []), key=accuracy, default=None)
        if dev:
            shutil.copy(os.path.join(renders, f"{pid}-{dev['look']}.png"), os.path.join(d, "img", f"{pid}-device.png"))
        rows.append((pid, params, r, dev))
    with open(os.path.join(d, "index.html"), "w") as f:
        f.write(compare_html(rows))
    return d


def fmt(r):
    return (f"accuracy {accuracy(r):.0f} &middot; on the ink {100 * float(r['precision']):.0f} % &middot; "
            f"ink covered {100 * float(r['recall']):.0f} % &middot; off by {float(r['chamfer_mm']):.2f} mm &middot; "
            f"{float(r['minutes']):.0f} min")


def compare_html(rows):
    cards = []
    for pid, params, r, dev in rows:
        dev_cell = (f'<figure><img src="img/{pid}-device.png" alt="{pid}, the device\'s {dev["look"]} look"><figcaption>Device look '
                    f'&ldquo;{html.escape(dev["look"])}&rdquo;<br>{fmt(dev)}</figcaption></figure>') if dev else ""
        cards.append(f"""<section><h2>{html.escape(pid)}</h2><div class="row">
<figure><img src="img/{pid}-original.png" alt="{pid}, the original"><figcaption>Original</figcaption></figure>
<figure><img src="img/{pid}-svg.png" alt="{pid}, the SVG as the stylus draws it"><figcaption>SVG ({html.escape(params['method'])}), as drawn<br>{fmt(r)}</figcaption></figure>
{dev_cell}</div></section>""")
    return f"""<!DOCTYPE html><html><head><meta charset="utf-8"><title>SVG line drawings: comparison</title>
<style>body{{font-family:system-ui,sans-serif;margin:2rem;}}.row{{display:flex;gap:1rem;flex-wrap:wrap}}figure{{margin:0;max-width:32%}}
img{{width:100%;border:1px solid #ccc}}figcaption{{font-size:.85rem;color:#444}}</style></head><body>
<h1>The gallery as SVG line drawings</h1>
{''.join(cards)}
</body></html>
"""


MEASURES_HEAD = "id\taccuracy\tprecision\trecall\tchamfer_mm\ttone\tstructure\tminutes\tmovements\tparameters\n"


def measures_line(pid, params, r):
    """One row of measures.tsv from a measured row of the art lab."""
    return (f"{pid}\t{accuracy(r):.1f}\t{float(r['precision']):.3f}\t{float(r['recall']):.3f}\t{float(r['chamfer_mm']):.3f}\t"
            f"{float(r['tone']):.3f}\t{float(r['structure']):.3f}\t{float(r['minutes']):.1f}\t{r['movements']}\t{json.dumps(params, sort_keys=True)}\n")


def write_measures(rows):
    """rows: [(id, params, measured row)]. Their rows of measures.tsv are replaced where
    they stand (new ones are added at the end); the rows of every other picture stay as
    they are: a run for some pictures, and the pictures another tool makes
    (examples/gallery/make_line_art.py), keep their measures."""
    path = os.path.join(OUT_SVG, "measures.tsv")
    new = {pid: measures_line(pid, params, r) for pid, params, r in rows}
    out = []
    if os.path.isfile(path):
        with open(path) as f:
            for line in f.readlines()[1:]:
                pid = line.split("\t", 1)[0]
                if line.strip():
                    out.append(new.pop(pid, line))
    out += [new[pid] for pid, _, _ in rows if pid in new]
    with open(path, "w") as f:
        f.write(MEASURES_HEAD)
        f.writelines(out)


def reroute(pictures):
    """The chosen pictures made again with the parameters measures.tsv records
    (the search is not run again): for a change of the route alone. The SVGs
    and measures.tsv are replaced; the measures before and after are printed."""
    path = os.path.join(OUT_SVG, "measures.tsv")
    old = {}
    order = []
    with open(path) as f:
        head = f.readline().rstrip("\n").split("\t")
        for line in f:
            r = dict(zip(head, line.rstrip("\n").split("\t")))
            old[r["id"]] = r
            order.append(r["id"])
    srcs = {pid: src for pid, src, _ in pictures}
    jobs = [(pid, srcs[pid], json.loads(old[pid]["parameters"]), os.path.join(OUT_SVG, f"{pid}.svg")) for pid in order if pid in srcs]
    for pid, _, _, _ in jobs:
        os.makedirs(os.path.join(WORK, pid), exist_ok=True)
    with ProcessPoolExecutor(max_workers=os.cpu_count()) as ex:
        made = list(ex.map(make_candidate, jobs))
    rows = measure([(svg, src, os.path.join(WORK, pid, "chosen.png")) for pid, src, _, svg in jobs], WORK)
    done = {}
    print(f"{'picture':20s} {'bridges':>7s} {'blank mm':>8s}   accuracy        minutes")
    for (pid, src, params, svg), (_, _, st) in zip(jobs, made):
        r = rows[svg]
        done[pid] = (params, r)
        o = old[pid]
        print(f"{pid:20s} {st.get('bridges', 0):7d} {st.get('blank_px', 0.0) / K * 0.256:8.1f}   {float(o['accuracy']):5.1f} -> {accuracy(r):5.1f}   "
              f"{float(o['minutes']):5.1f} -> {float(r['minutes']):5.1f}")
    write_measures([(pid, done[pid][0], done[pid][1]) for pid in order if pid in done])     # the other rows stay as they are
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ids", default="")
    ap.add_argument("--rounds", type=int, default=2)
    ap.add_argument("--minutes", type=float, default=30.0, help="drawing time above which a candidate is penalized")
    ap.add_argument("--no-page", action="store_true")
    ap.add_argument("--reroute", action="store_true",
                    help="no search: each picture of measures.tsv made again with its recorded parameters (a change of the route)")
    args = ap.parse_args()
    if not os.path.isfile(LAB):
        raise SystemExit(f"{LAB} is missing: build it (cmake --build build/debug --target sot-art-lab)")
    catalog = json.load(open(CATALOG))
    base = os.path.dirname(CATALOG)
    only = [s for s in args.ids.split(",") if s]
    pictures = []
    for p in catalog["pictures"]:
        if only and p["id"] not in only:
            continue
        if not only and p.get("kind") != "raster":
            continue
        src = os.path.normpath(os.path.join(base, p["file"]))
        if not os.path.isfile(src):
            print(f"{p['id']}: {src} missing: left out")
            continue
        pictures.append((p["id"], src, None))
    if not pictures:
        raise SystemExit("no pictures")
    os.makedirs(WORK, exist_ok=True)
    os.makedirs(OUT_SVG, exist_ok=True)
    if args.reroute:
        return reroute(pictures)
    chosen = search(pictures, args.rounds, args.minutes, WORK)
    # The chosen ones, drawn once more with their renders, into the catalog's folder.
    final = []
    for pid, src, method in pictures:
        params, _ = chosen[pid]
        svg = os.path.join(OUT_SVG, f"{pid}.svg")
        make_candidate((pid, src, params, svg))
        final.append((svg, src, os.path.join(WORK, pid, "chosen.png")))
    rows = measure(final, WORK)
    for (svg, src, png), (pid, _, _) in zip(final, pictures):
        r = rows[svg]
        r["_png"] = png
        chosen[pid] = (chosen[pid][0], r)
    write_measures([(pid, chosen[pid][0], chosen[pid][1]) for pid, _, _ in pictures])
    for pid, _, _ in pictures:
        params, r = chosen[pid]
        print(f"{pid:20s} {params['method']:5s} accuracy {accuracy(r):5.1f}  precision {float(r['precision']):.2f}  recall {float(r['recall']):.2f}  "
              f"chamfer {float(r['chamfer_mm']):.2f} mm  {float(r['minutes']):5.1f} min")
    if not args.no_page:
        looks, renders = device_looks([p[0] for p in pictures], WORK)
        d = page(pictures, chosen, looks, renders, WORK)
        print("comparison:", os.path.join(d, "index.html"))


if __name__ == "__main__":
    sys.exit(main())
