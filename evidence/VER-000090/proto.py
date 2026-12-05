#!/usr/bin/env python3
"""REQ-CHAT-20261205-017, design stage: PROTOTYPE (Python) of the PC vectorizer
(tools/vectorize/vectorize.py) at other working resolutions and with
device-feasible substitutes, to estimate what the on-device version can reach.

These are ESTIMATES from a Python prototype. The accuracy of the device version
must in the end come from the C++ core through sot-art-lab.

Every drawing is scored by the unchanged C++ scorer (sot-art-lab score-svg, the
device's own SVG reader, planner, margin and embedded limits, built from HEAD in
tmp/req017/build) against the full original, and its planned path is written by
tmp/req017/pathdump (the same pipeline) to measure the paper the line crosses.

K = processing pixels per drawing unit (1 unit = 0.256 mm). All parameters are in
drawing units (as in vectorize.py) and are multiplied by K; the few constants that
vectorize.py gives in pixels at K = 2 are converted to units here so that K = 2
reproduces vectorize.py exactly.
"""
import csv
import json
import math
import os
import subprocess
import sys
import time

import cv2
import numpy as np
from PIL import Image, ImageOps

ROOT = "/home/dev/Sketch-O-Tron"
sys.path.insert(0, os.path.join(ROOT, "tools", "vectorize"))
import vectorize as V  # noqa: E402

TMP = os.path.join(ROOT, "tmp", "req017")
LAB = os.path.join(TMP, "build", "sot-art-lab")
DUMP = os.path.join(TMP, "pathdump")
INNER = (519, 348)
LINE = 1.6
MAX_SHAPE = 400


# ---- pictures ------------------------------------------------------------------
def pictures():
    cat = json.load(open(os.path.join(ROOT, "examples", "gallery", "catalog.json")))
    out = []
    for p in cat["pictures"]:
        if p.get("kind") == "raster":
            out.append((p["id"], os.path.normpath(os.path.join(ROOT, "examples", "gallery", p["file"]))))
    return out


def chosen_params():
    rows = csv.DictReader(open(os.path.join(ROOT, "examples", "gallery", "svg", "measures.tsv")), delimiter="\t")
    return {r["id"]: json.loads(r["parameters"]) for r in rows}


def fit_to(gray, K, up=cv2.INTER_CUBIC):
    H, W = gray.shape
    s = min(INNER[0] * K / W, INNER[1] * K / H)
    w, h = max(1, round(W * s)), max(1, round(H * s))
    return cv2.resize(gray, (w, h), interpolation=cv2.INTER_AREA if s < 1 else up)


def read_sotg(path):
    b = open(path, "rb").read()
    assert b[:4] == b"SOTG"
    w = b[4] | (b[5] << 8)
    h = b[6] | (b[7] << 8)
    return np.frombuffer(b[8:8 + w * h], np.uint8).reshape(h, w).astype(np.float32) / 255.0


def load_rgb(path):
    im = ImageOps.exif_transpose(Image.open(path))
    if im.mode in ("RGBA", "LA", "P"):
        im = im.convert("RGBA")
        white = Image.new("RGBA", im.size, (255, 255, 255, 255))
        im = Image.alpha_composite(white, im)
    return im.convert("RGB")


def jpeg_upload(path, N, limit=64 * 1024):
    """The browser's reduction to N px on the long side, as a JPEG of at most
    `limit` bytes (quality stepped down from 90 until it fits), decoded as luma."""
    import io
    im = load_rgb(path)
    s = min(1.0, N / max(im.size))
    w, h = max(1, int(im.size[0] * s)), max(1, int(im.size[1] * s))
    small = im.resize((w, h), Image.LANCZOS) if s < 1 else im
    for q in (90, 85, 80, 75, 70, 65, 60, 55, 50, 45, 40):
        bio = io.BytesIO()
        small.save(bio, "JPEG", quality=q, subsampling=2)
        if bio.tell() <= limit:
            break
    data = bio.getvalue()
    g = np.asarray(Image.open(io.BytesIO(data)).convert("L"), np.float32) / 255.0
    return g, len(data), q


def source(pid, src, K, kind):
    """The working picture at K: 'orig' (the full original, the PC's input), 'store'
    (the device's stored 160 px grey copy, upscaled bilinearly), 'store_nn' (the same,
    nearest/box as the device's resampleInto does today), 'jpgN' (an upload reduced to
    N px as JPEG <= 64 KB, decoded at the working size)."""
    if kind == "orig":
        return fit_to(V.load_gray(src), K), {}
    if kind in ("frame", "frame112"):
        # the stored copy framed into the 160-px-wide working canvas of today's
        # pipeline (converted.tone, the "before" view), then upscaled
        g = fit_to(read_sotg(os.path.join(ROOT, "build", "gallery", f"{pid}.gray")), (160 if kind == "frame" else 112) / 519)
        return fit_to(g, K, cv2.INTER_LINEAR), {"frame": list(g.shape)}
    if kind in ("store", "store_nn"):
        g = read_sotg(os.path.join(ROOT, "build", "gallery", f"{pid}.gray"))
        return fit_to(g, K, cv2.INTER_LINEAR if kind == "store" else cv2.INTER_NEAREST), {}
    if kind.startswith("jpg"):
        N = int(kind[3:])
        g, n, q = jpeg_upload(src, N)
        return fit_to(g, K, cv2.INTER_LINEAR), {"bytes": n, "q": q, "src_px": list(g.shape)}
    raise ValueError(kind)


# ---- substitutes -----------------------------------------------------------------
DEFAULT_OPT = {"blur": "cv", "open": "cv", "speck": "cc", "trace": "pc", "contour": "cv", "hatch": "pc", "route": "postman"}


def gblur(img, sigma, mode):
    if sigma < 0.15:
        return img
    if mode == "cv":
        return cv2.GaussianBlur(img, (0, 0), sigma)
    # Integer separable Gaussian as the device would run it in bands: kernel to
    # 3 sigma, Q12 weights, replicated borders; 8-bit or 16-bit (Q8) results.
    R = max(1, int(math.ceil(3 * sigma)))
    x = np.arange(-R, R + 1)
    g = np.exp(-x * x / (2 * sigma * sigma))
    g /= g.sum()
    w = np.round(g * 4096).astype(np.int64)
    w[R] += 4096 - w.sum()
    a = np.round(np.clip(img, 0, 1) * 255).astype(np.int64)
    H, W = a.shape
    p = np.pad(a, ((0, 0), (R, R)), mode="edge")
    h = np.zeros_like(a)
    for i in range(2 * R + 1):
        h += w[i] * p[:, i:i + W]
    h = (h + 2048) >> 12 if mode == "q8" else (h + 8) >> 4
    p = np.pad(h, ((R, R), (0, 0)), mode="edge")
    v = np.zeros_like(h)
    for i in range(2 * R + 1):
        v += w[i] * p[i:i + H, :]
    v = (v + 2048) >> 12
    return (v / (255.0 if mode == "q8" else 65280.0)).astype(np.float32)


def se(r):
    """The disk of radius r pixels (cv2's ellipse), or None when it is under half a pixel."""
    if r < 0.5:
        return None
    rr = max(1, int(round(r)))
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * rr + 1, 2 * rr + 1))


def spans(k):
    """Half-width of each row of a symmetric structuring element."""
    c = k.shape[1] // 2
    return [int(np.count_nonzero(k[i])) // 2 for i in range(k.shape[0])]


def bit_morph(mask, k, erode):
    """Erosion/dilation of a 1-bit image row by row with the element's row spans
    (what the device does on bitsets: per output row, AND/OR of 2r+1 input rows,
    each shifted by -w..w). Border as cv2: outside counts as set for erosion and
    clear for dilation."""
    H, W = mask.shape
    hw = spans(k)
    R = len(hw) // 2
    fill = erode
    out = np.full((H, W), erode, bool)
    pad = np.pad(mask, ((R, R), (max(hw), max(hw))), constant_values=fill)
    for i, w in enumerate(hw):
        rows = pad[i:i + H]
        acc = np.full((H, W), erode, bool)
        for dx in range(-w, w + 1):
            sl = rows[:, max(hw) + dx:max(hw) + dx + W]
            acc = (acc & sl) if erode else (acc | sl)
        out = (out & acc) if erode else (out | acc)
    return out


def opening(mask, r, mode):
    k = se(r)
    if k is None:
        return mask.copy()
    if mode == "cv":
        return cv2.morphologyEx(mask.astype(np.uint8), cv2.MORPH_OPEN, k).astype(bool)
    if mode == "square":
        k = np.ones_like(k)
        return cv2.morphologyEx(mask.astype(np.uint8), cv2.MORPH_OPEN, k).astype(bool)
    if mode == "bitset":
        return bit_morph(bit_morph(mask, k, True), k, False)
    raise ValueError(mode)


def erode(mask, r, mode):
    k = se(r)
    if k is None:
        return mask.copy()
    if mode == "bitset":
        return bit_morph(mask, k, True)
    return cv2.erode(mask.astype(np.uint8), k).astype(bool)


def specks(mask, min_area, mode):
    if min_area <= 1.0:
        return mask   # every component has at least one pixel
    if mode == "cc":
        return V.remove_specks(mask, min_area)
    if mode == "fill":
        return fill_specks(mask, min_area)
    raise ValueError(mode)


def fill_specks(mask, min_area):
    """Speck removal without labels: a fill bounded to `min_area` pixels starts only at
    pixels with no set neighbour already scanned (W, NW, N, NE), which every component's
    first pixel in raster order is; a fill that stays under the bound is a speck and is
    cleared. Memory: the fill's own list (< min_area entries). Exact."""
    m = mask.copy()
    H, W = m.shape
    A = int(math.ceil(min_area))
    ys, xs = np.nonzero(m)
    up = np.zeros_like(m)
    up[:, 1:] |= m[:, :-1]
    up[1:, :] |= m[:-1, :]
    up[1:, 1:] |= m[:-1, :-1]
    up[1:, :-1] |= m[:-1, 1:]
    starts = np.nonzero(m & ~up)
    for y0, x0 in zip(*starts):
        if not m[y0, x0]:
            continue
        seen = {(y0, x0)}
        stack = [(y0, x0)]
        big = False
        while stack and not big:
            y, x = stack.pop()
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    yy, xx = y + dy, x + dx
                    if 0 <= yy < H and 0 <= xx < W and m[yy, xx] and (yy, xx) not in seen:
                        seen.add((yy, xx))
                        stack.append((yy, xx))
                        if len(seen) >= A:
                            big = True
                            break
                if big:
                    break
        if not big:
            for y, x in seen:
                m[y, x] = False
    return m


# ---- tracing on a read-only skeleton ------------------------------------------------
def trace_bitset(skel, spur):
    """The skeleton traced as the device would: the skeleton is never written; nodes
    (ends and junctions, under vectorize.py's staircase rule) are kept in a sorted
    list; a chain between nodes is walked from both ends and kept from the end first
    in raster order (direct node-node steps likewise); a closed loop without nodes is
    kept when walked from its first pixel in raster order. Same chains as V.trace."""
    H, W = skel.shape

    def on(y, x):
        return 0 <= y < H and 0 <= x < W and skel[y, x]

    def nbrs(y, x):
        out = []
        for dy, dx in V.NB:
            yy, xx = y + dy, x + dx
            if not on(yy, xx):
                continue
            if dy and dx and (on(y, x + dx) or on(y + dy, x)):
                continue
            out.append((yy, xx))
        return out

    ys, xs = np.nonzero(skel)
    deg = {}
    nodes = []
    for y, x in zip(ys.tolist(), xs.tolist()):
        n = nbrs(y, x)
        if len(n) != 2:
            nodes.append((y, x))
    node_set = set(nodes)   # device: binary search in the sorted list

    def walk(a, b):
        path = [a, b]
        prev, cur = a, b
        while cur not in node_set:
            nx = [c for c in nbrs(*cur) if c != prev]
            if not nx:
                break
            prev, cur = cur, nx[0]
            path.append(cur)
            if cur == a:
                break
        return path

    strokes = []
    for a in nodes:
        for b in nbrs(*a):
            p = walk(a, b)
            end = p[-1]
            if end == a and len(p) > 2:
                # a loop through one node: walked both ways; keep the direction whose
                # first step is first in raster order
                if p[1] < p[-2]:
                    strokes.append(p)
            elif end in node_set:
                if a < end or (a == end):
                    strokes.append(p)
                # (a > end: walked from `end`)
            else:
                strokes.append(p)
    # loops without nodes
    for y, x in zip(ys.tolist(), xs.tolist()):
        if (y, x) in node_set:
            continue
        n = nbrs(y, x)
        if len(n) != 2:
            continue
        start = (y, x)
        path = [start, n[0]]
        prev, cur = start, n[0]
        ok = True
        while cur != start:
            if cur in node_set or cur < start:
                ok = False
                break
            nx = [c for c in nbrs(*cur) if c != prev]
            if not nx:
                ok = False
                break
            prev, cur = cur, nx[0]
            path.append(cur)
        if ok and n[0] < n[1]:
            strokes.append(path)
    out = []
    ndeg = {}
    for p in strokes:
        pass
    for p in strokes:
        a, b = p[0], p[-1]
        da = len(nbrs(*a)) if a in node_set else 2
        db = len(nbrs(*b)) if b in node_set else 2
        ends_free = da == 1 or db == 1
        ends_joined = da >= 3 or db >= 3
        if ends_free and ends_joined and len(p) < spur:
            continue
        arr = np.array([[q[1], q[0]] for q in p], np.float32)
        out.append(arr)
    return out, len(nodes)


def boundary_contours(mask, eps, min_pts, opt):
    """Outlines without a contour labeller: the region's boundary pixels (set, with a
    clear 4-neighbour) traced as chains by the same tracer, smoothed and simplified."""
    m = mask
    inner = m.copy()
    inner[1:, :] &= m[:-1, :]
    inner[:-1, :] &= m[1:, :]
    inner[:, 1:] &= m[:, :-1]
    inner[:, :-1] &= m[:, 1:]
    b = m & ~inner
    b = V.thin(b)   # boundary corners can be two pixels thick
    lines, _ = trace_bitset(b, 0) if opt["trace"] == "bitset" else (V.trace(b, 0), 0)
    out = []
    for p in lines:
        if len(p) < min_pts:
            continue
        closed = np.hypot(*(p[0] - p[-1])) <= 1.5
        out.append(V.simplify(V.smooth(p, closed), eps, closed))
    return out


def contours(mask, eps, K, opt):
    min_pts = max(3, int(round(3 * K)))
    if opt["contour"] == "boundary":
        return boundary_contours(mask, eps, min_pts, opt)
    cs, _ = cv2.findContours(mask.astype(np.uint8), cv2.RETR_LIST, cv2.CHAIN_APPROX_NONE)
    out = []
    for c in cs:
        p = c.reshape(-1, 2).astype(np.float32)
        if len(p) < min_pts:
            continue
        out.append(V.simplify(V.smooth(p, True), eps, True))
    return out


# ---- streamed hatching ------------------------------------------------------------
def hatch_stream(mask, spacing, angle_deg, K, joins=True):
    """Hatching as rows arrive: every hatch line keeps only its open run (start) and its
    last finished run's end; a run becomes a stroke when the line leaves the mask, and a
    finished run's end is joined to the nearest run start on the next line (within 2.5
    spacings, the join inside the mask) once the rows of both have been seen: a band of
    2.5 spacings. The router merges runs and joins that share ends."""
    H, W = mask.shape
    t = math.radians(angle_deg)
    d = np.array([math.cos(t), math.sin(t)])
    n = np.array([-math.sin(t), math.cos(t)])
    corners = np.array([[0, 0], [W, 0], [0, H], [W, H]], float)
    pn, pd = corners @ n, corners @ d
    min_len = 1.0 * K
    ts = np.arange(pd.min(), pd.max(), 0.5)
    runs_per_line = []
    off = pn.min() + spacing / 2
    while off < pn.max():
        x = off * n[0] + ts * d[0]
        y = off * n[1] + ts * d[1]
        xi, yi = np.round(x).astype(int), np.round(y).astype(int)
        ok = (xi >= 0) & (xi < W) & (yi >= 0) & (yi < H)
        inside = np.zeros(len(ts), bool)
        inside[ok] = mask[yi[ok], xi[ok]]
        edges = np.diff(np.concatenate([[0], inside.astype(np.int8), [0]]))
        runs = []
        for a, b in zip(np.nonzero(edges == 1)[0], np.nonzero(edges == -1)[0]):
            if (b - a) * 0.5 >= min_len:
                runs.append((np.array([x[a], y[a]]), np.array([x[b - 1], y[b - 1]])))
        runs_per_line.append(runs)
        off += spacing
    # (the samples above are the same as a row scan's: the row order only changes
    # when a run is known, not which runs there are)
    strokes = []
    for li, runs in enumerate(runs_per_line):
        for a, b in runs:
            strokes.append(np.array([a, b], np.float32))
    if not joins:
        return strokes

    def inside_seg(p, q):
        m = max(2, int(np.hypot(*(q - p)) * 2))
        for s_ in np.linspace(0, 1, m):
            xx, yy = int(round(p[0] + (q[0] - p[0]) * s_)), int(round(p[1] + (q[1] - p[1]) * s_))
            if not (0 <= xx < W and 0 <= yy < H and mask[yy, xx]):
                return False
        return True

    # serpentine: line k is drawn forwards for even k, backwards for odd k; the end of
    # each run of line k joins the nearest free start of a run of line k+1. In row
    # order the decision for an end waits until the band past it has been read.
    for li in range(len(runs_per_line) - 1):
        cur, nxt = runs_per_line[li], runs_per_line[li + 1]
        fwd = li % 2 == 0
        ends = [(b if fwd else a) for a, b in cur]
        starts = [(b if fwd else a) for a, b in nxt]   # the next line runs the other way
        # process ends in row order (the scan reaches them in that order)
        order = sorted(range(len(ends)), key=lambda i: (ends[i][1], ends[i][0]))
        taken = set()
        for i in order:
            e = ends[i]
            best, bd = None, None
            for j, s_ in enumerate(starts):
                if j in taken:
                    continue
                dd = np.hypot(*(s_ - e))
                if dd <= spacing * 2.5 and (bd is None or dd < bd) and inside_seg(e, s_):
                    best, bd = j, dd
            if best is not None:
                taken.add(best)
                strokes.append(np.array([e, starts[best]], np.float32))
    return strokes


def hatch(mask, spacing, angle, K, opt):
    if opt["hatch"] == "pc":
        return V.hatch(mask, spacing, angle, min_len=1.0 * K)
    if opt["hatch"] == "stream":
        return hatch_stream(mask, spacing, angle, K, True)
    if opt["hatch"] == "runs":
        return hatch_stream(mask, spacing, angle, K, False)
    raise ValueError(opt["hatch"])


# ---- the methods (vectorize.py's, with K and the substitutes) ----------------------
def centerlines(mask, params, K, opt, stats):
    skel = V.thin(mask)
    spur = params.get("spur", 6) * K
    if opt["trace"] == "bitset":
        lines, nn = trace_bitset(skel, spur)
        stats["skeleton_nodes"] = stats.get("skeleton_nodes", 0) + nn
    else:
        lines = V.trace(skel, spur=spur)
    stats["skeleton_px"] = stats.get("skeleton_px", 0) + int(skel.sum())
    stats["chain_px_max"] = max(stats.get("chain_px_max", 0), max((len(p) for p in lines), default=0))
    stats["chains"] = stats.get("chains", 0) + len(lines)
    eps = params.get("eps", 0.3) * K
    out = []
    for p in lines:
        q = V.simplify(V.smooth(p, False), eps, False)
        if len(q) >= 2 and V.polylen(q) >= params.get("min_len", 0.8) * K:
            out.append(q)
    return out


def method_ink(gray, params, K, opt, stats):
    g = gblur(gray, 0.3 * K, opt["blur"])
    ink = g < params["threshold"]
    ink = specks(ink, (params.get("speck", 0.6) * K) ** 2, opt["speck"])
    stats["ink_px"] = int(ink.sum())
    strokes = centerlines(ink, params, K, opt, stats)
    broad = opening(ink, params["thick"] * K / 2, opt["open"])
    broad = specks(broad, (2 * params["thick"] * K) ** 2, opt["speck"])
    inset = erode(broad, LINE * K / 2, opt["open"])
    if not inset.any():
        return strokes
    strokes += contours(inset, params.get("eps", 0.3) * K, K, opt)
    if params["spacing"] > 0:
        strokes += hatch(inset, params["spacing"] * K, params["angle"], K, opt)
        if params.get("cross", 0) > 0:
            dark = gblur(gray, 1.0 * K, opt["blur"]) < params["cross"]
            dark = erode(dark & inset, 0.5 * K, opt["open"])
            strokes += hatch(dark, params["spacing"] * K, params["angle"] + 90, K, opt)
    return strokes


def xdog_mask(gray, sigma, edge, opt, k=1.6, p=20.0, eps=0.75, phi=8.0):
    """XDoG lines as the binary mask the method uses: (1+p) g1 - p g2 below a threshold
    (the tanh of vectorize.py's xdog() followed by '< edge' is that threshold)."""
    g1 = gblur(gray, sigma, opt["blur"])
    g2 = gblur(gray, sigma * k, opt["blur"])
    d = (1 + p) * g1 - p * g2
    if opt["blur"] == "cv":
        lines = np.where(d >= eps, 1.0, 1.0 + np.tanh(phi * (d - eps)))
        return lines < edge
    T = eps + math.atanh(edge - 1.0) / phi
    return d < T


def method_tone(gray, params, K, opt, stats):
    edge = xdog_mask(gray, params["sigma"] * K, params["edge"], opt)
    edge = specks(edge, (params.get("speck", 1.0) * K) ** 2, opt["speck"])
    stats["ink_px"] = int(edge.sum())
    strokes = centerlines(edge, params, K, opt, stats)
    blur = gblur(gray, params.get("tone_blur", 1.5) * K, opt["blur"])
    for i, level in enumerate(params["levels"]):
        m = blur < level
        m = specks(m, (params["spacing"] * K * 2) ** 2, opt["speck"])
        strokes += hatch(m, params["spacing"] * K, params["angle"] + i * 60, K, opt)
    return strokes


def method_tone_src(gray, params, K, opt, stats, src):
    """The tone method with every blur done on the stored 160 px picture (small band
    buffers on the device) and the blurred fields upsampled bilinearly to the working
    frame only where they are thresholded (XDoG lines, tone layers)."""
    h, w = gray.shape
    sc = w / src.shape[1]   # working pixels per source pixel

    def up(img):
        return cv2.resize(img, (w, h), interpolation=cv2.INTER_LINEAR)

    sig = params["sigma"] * K / sc
    g1 = up(gblur(src, sig, opt["blur"]))
    g2 = up(gblur(src, sig * 1.6, opt["blur"]))
    d = 21.0 * g1 - 20.0 * g2
    T = 0.75 + math.atanh(params["edge"] - 1.0) / 8.0
    edge = d < T
    edge = specks(edge, (params.get("speck", 1.0) * K) ** 2, opt["speck"])
    stats["ink_px"] = int(edge.sum())
    strokes = centerlines(edge, params, K, opt, stats)
    blur = up(gblur(src, params.get("tone_blur", 1.5) * K / sc, opt["blur"]))
    for i, level in enumerate(params["levels"]):
        m = blur < level
        m = specks(m, (params["spacing"] * K * params.get("island", 2.0)) ** 2, opt["speck"])
        strokes += hatch(m, params["spacing"] * K, params["angle"] + i * 60, K, opt)
    return strokes


METHODS = {"ink": method_ink, "tone": method_tone}


# ---- routes ---------------------------------------------------------------------
def ink_mask(gray, K, opt):
    dark = gblur(gray, 0.5 * K, opt["blur"]) < 0.6
    k = se(LINE * K / 2)
    m = cv2.dilate(dark.astype(np.uint8), k).astype(bool) if k is not None else dark
    c = opt.get("inkgrid", 0)
    if c:
        # a coarse grid of cells of c units, set where any of the cell is dark (what the
        # device keeps for the router: (519/c) x (348/c) bits), looked up per pixel
        cp = max(1, int(round(c * K)))
        H, W = m.shape
        gh, gw = (H + cp - 1) // cp, (W + cp - 1) // cp
        pad = np.zeros((gh * cp, gw * cp), bool)
        pad[:H, :W] = m
        grid = pad.reshape(gh, cp, gw, cp).any(axis=(1, 3))
        m = np.repeat(np.repeat(grid, cp, 0), cp, 1)[:H, :W]
    return m


def build_graph(strokes, seg):
    ends, polys = [], []
    for st in strokes:
        st = np.asarray(st, np.float32)
        if len(st) < 2 or V.polylen(st) < 1e-3:
            continue
        if seg is not None:
            st = V.densify(st, seg)
            acc, start = 0.0, 0
            steps = np.hypot(*np.diff(st, axis=0).T)
            for i in range(1, len(st)):
                acc += steps[i - 1]
                if acc >= seg or i == len(st) - 1:
                    polys.append(st[start:i + 1])
                    ends.append(st[start])
                    ends.append(st[i])
                    start, acc = i, 0.0
        else:
            polys.append(st)
            ends.append(st[0])
            ends.append(st[-1])
    return ends, polys


def route_postman(strokes, gray, K, opt, seg_units=12.0, reach_units=500.0, stats=None, per=12, kstraight=8, entry=None, dark=None):
    """vectorize.py's route() with its pixel constants given in units (seg 24 px and
    reach 1000 px at K = 2), optionally without the cuts (seg_units None)."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components, dijkstra
    from scipy.spatial import cKDTree
    paper_weight, time_weight = 1.0, 0.05
    seg = None if seg_units is None else seg_units * K
    reach = reach_units * K
    if dark is None:
        dark = ink_mask(gray, K, opt)
    H, W = gray.shape
    ends, polys = build_graph(strokes, seg)
    if not polys:
        return np.zeros((0, 2), np.float32)
    ends = np.array(ends, np.float64)
    u = V.Union(len(ends))
    for a, b in cKDTree(ends).query_pairs(r=1.0):
        u.join(a, b)
    roots = np.array([u.find(i) for i in range(len(ends))])
    uniq, node_of = np.unique(roots, return_inverse=True)
    N = len(uniq)
    pos = np.zeros((N, 2))
    np.add.at(pos, node_of, ends)
    pos /= np.bincount(node_of, minlength=N)[:, None]
    edges = [(int(node_of[2 * k]), int(node_of[2 * k + 1]), poly) for k, poly in enumerate(polys)]
    E_draw = len(edges)
    if N == 1 and len(edges) and all(e[0] == e[1] for e in edges):
        pass
    pts_total = sum(len(p) for p in polys)

    def add_join(a, b):
        edges.append((a, b, np.array([pos[a], pos[b]], np.float32)))

    ii = [e[0] for e in edges]
    jj = [e[1] for e in edges]
    comp = connected_components(coo_matrix((np.ones(len(ii)), (ii, jj)), shape=(N, N)), directed=False)[1]
    ncomp = int(comp.max()) + 1
    tree = cKDTree(pos)
    cu = V.Union(N)
    joins = []
    k = min(12, N)
    if k > 1:
        dist, idx = tree.query(pos, k=k)
        a_i = np.repeat(np.arange(N), k)
        b_i = idx.reshape(-1)
        ok = (b_i < N) & (comp[a_i] != comp[b_i])
        a_i, b_i = a_i[ok], b_i[ok]
        if len(a_i):
            pc, ln = V.paper(dark, pos[a_i], pos[b_i])
            cost = paper_weight * pc + time_weight * ln
            for c, a, b in sorted(zip(cost.tolist(), a_i.tolist(), b_i.tolist())):
                if cu.join(comp[a], comp[b]):
                    joins.append((a, b))
    groups = {}
    for a in range(N):
        groups.setdefault(cu.find(comp[a]), []).append(a)
    while len(groups) > 1:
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
                pc, ln = V.paper(dark, pos[a_i], pos[b_i])
                j = int(np.argmin(paper_weight * pc + time_weight * ln))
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
        L = V.polylen(poly)
        if key not in best_edge or L < best_edge[key][1]:
            best_edge[key] = (e, L)
    ii = [k_[0] for k_ in best_edge] + [k_[1] for k_ in best_edge]
    jj = [k_[1] for k_ in best_edge] + [k_[0] for k_ in best_edge]
    ww = [v[1] + 1e-6 for v in best_edge.values()] * 2
    G = coo_matrix((ww, (ii, jj)), shape=(N, N)).tocsr()
    ncand = 0

    def candidates(nodes, per=per):
        nonlocal ncand
        out = []
        for i in range(0, len(nodes), 256):
            src = nodes[i:i + 256]
            d = dijkstra(G, indices=src, limit=reach)[:, nodes]
            d[np.arange(len(src)), np.arange(i, i + len(src))] = np.inf
            k2 = min(per, d.shape[1] - 1)
            if k2 < 1:
                continue
            near = np.argpartition(d, k2, axis=1)[:, :k2]
            dist = np.take_along_axis(d, near, axis=1)
            ok = np.isfinite(dist)
            a_i = np.repeat(src, k2).reshape(len(src), k2)[ok]
            b_i = nodes[near[ok]]
            out += list(zip((time_weight * dist[ok]).tolist(), a_i.tolist(), b_i.tolist(), [0] * len(a_i)))
        if len(nodes) > 1:
            kq = min(kstraight, len(nodes))
            _, idx = cKDTree(pos[nodes]).query(pos[nodes], k=kq)
            idx = np.atleast_2d(idx)
            a_i = np.repeat(nodes, kq)
            b_i = nodes[idx.reshape(-1)]
            ok = a_i != b_i
            a_i, b_i = a_i[ok], b_i[ok]
            if len(a_i):
                pc, ln = V.paper(dark, pos[a_i], pos[b_i])
                out += list(zip((paper_weight * pc + time_weight * ln).tolist(), a_i.tolist(), b_i.tolist(), [1] * len(a_i)))
        ncand = max(ncand, len(out))
        return out

    matched = {}
    todo = odd
    for _ in range(6):
        if len(todo) < 2:
            break
        cands = candidates(todo)
        cands.sort()
        for c, a, b, kind in cands:
            if a in matched or b in matched:
                continue
            matched[a] = matched[b] = (c, min(a, b), max(a, b), kind)
        rest = np.array([a for a in todo.tolist() if a not in matched], dtype=todo.dtype)
        if len(rest) == len(todo):
            break
        todo = rest
    left = [a for a in odd.tolist() if a not in matched]
    while len(left) > 1:
        _, idx = cKDTree(pos[left]).query(pos[left], k=2)
        pairs = []
        for i, j in enumerate(idx[:, 1].tolist()):
            if i == j:
                continue
            a, b = left[i], left[j]
            pc, ln = V.paper(dark, pos[a], pos[b])
            pairs.append((float(paper_weight * pc[0] + time_weight * ln[0]), min(a, b), max(a, b)))
        pairs.sort()
        before = len(left)
        for c, a, b in pairs:
            if a in matched or b in matched:
                continue
            matched[a] = matched[b] = (c, a, b, 1)
        left = [a for a in left if a not in matched]
        if len(left) == before:
            a, b = left[0], left[1]
            pc, ln = V.paper(dark, pos[a], pos[b])
            matched[a] = matched[b] = (float(paper_weight * pc[0] + time_weight * ln[0]), min(a, b), max(a, b), 1)
            left = left[2:]
    pairs = sorted({v for v in matched.values()}, reverse=True)
    opened = pairs[0][1:3] if pairs else None
    if entry is not None and pairs:
        # A tile entered from `entry`: leave open the pair that makes the way in cheapest
        # (its join from the entry, less the pair's own cost that is saved).
        ent = np.asarray(entry, np.float64)
        best_k, best_c = 0, None
        for kk, pr in enumerate(pairs[:64]):
            for nd in pr[1:3]:
                pc_, ln_ = V.paper(dark, ent, pos[nd])
                c_ = paper_weight * pc_[0] + time_weight * ln_[0] - pr[0]
                if best_c is None or c_ < best_c:
                    best_c, best_k = c_, kk
        pairs = [pairs[best_k]] + pairs[:best_k] + pairs[best_k + 1:]
        opened = pairs[0][1:3]
    back = [p for p in pairs[1:] if p[3] == 0]
    for c, a, b, kind in pairs[1:]:
        if kind == 1:
            add_join(a, b)
    retraced = 0
    if back:
        src = np.array(sorted({p[1] for p in back}))
        for i in range(0, len(src), 256):
            ss = src[i:i + 256]
            _, pred = dijkstra(G, indices=ss, limit=reach, return_predecessors=True)
            row_of = {a: r for r, a in enumerate(ss.tolist())}
            for c, a, b, kind in back:
                if a not in row_of:
                    continue
                pr = pred[row_of[a]]
                cur = b
                while cur != a and cur >= 0:
                    prv = int(pr[cur])
                    e, _ = best_edge[(min(prv, cur), max(prv, cur))]
                    ea, eb, poly = edges[e]
                    edges.append((ea, eb, poly))
                    retraced += 1
                    cur = prv
    if stats is not None:
        stats.update({"nodes": N, "edges_drawn": E_draw, "edges_total": len(edges), "components": ncomp, "odd": int(len(odd)),
                      "cand_max": ncand, "graph_points": pts_total, "retraced_edges": retraced})
    return euler(edges, pos, opened, W, H, N, entry)


def euler(edges, pos, opened, W, H, N, entry=None):
    if opened is not None:
        a, b = opened
        if entry is not None:
            da = math.hypot(*(pos[a] - np.asarray(entry)))
            db = math.hypot(*(pos[b] - np.asarray(entry)))
        else:
            da = min(pos[a][0], pos[a][1], W - pos[a][0], H - pos[a][1])
            db = min(pos[b][0], pos[b][1], W - pos[b][0], H - pos[b][1])
        start = a if da <= db else b
    elif entry is not None:
        start = int(np.argmin(np.hypot(pos[:, 0] - entry[0], pos[:, 1] - entry[1])))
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
    return line[keep]


def route_tiled(strokes, gray, K, opt, cap=1024, per=12, kstraight=8, stats=None):
    """The postman route in tiles of at most `cap` stroke ends (bounded memory): the
    strokes are split by their midpoints (recursive halving of the longer side), the
    tiles are visited nearest first from the corner, each tile is routed as one line
    entered from where the previous one ended (joined straight), with at most `per`
    retrace and `kstraight` straight candidates per odd node."""
    H, W = gray.shape
    dark = ink_mask(gray, K, opt)
    items = []
    for st in strokes:
        st = np.asarray(st, np.float32)
        if len(st) >= 2 and V.polylen(st) >= 1e-3:
            items.append(st)
    if not items:
        return np.zeros((0, 2), np.float32)
    mids = np.array([(s_[0] + s_[-1]) / 2 for s_ in items])
    leaves = []

    def split(idx, x0, y0, x1, y1):
        if 2 * len(idx) <= cap or len(idx) <= 1:
            leaves.append(idx)
            return
        if x1 - x0 >= y1 - y0:
            m = float(np.median(mids[idx, 0]))
            a = idx[mids[idx, 0] <= m]
            b = idx[mids[idx, 0] > m]
            if len(a) == 0 or len(b) == 0:
                leaves.append(idx)
                return
            split(a, x0, y0, m, y1)
            split(b, m, y0, x1, y1)
        else:
            m = float(np.median(mids[idx, 1]))
            a = idx[mids[idx, 1] <= m]
            b = idx[mids[idx, 1] > m]
            if len(a) == 0 or len(b) == 0:
                leaves.append(idx)
                return
            split(a, x0, y0, x1, m)
            split(b, x0, m, x1, y1)

    split(np.arange(len(items)), 0, 0, W, H)
    # visit the tiles nearest first, from the corner
    cur = np.array([0.0, 0.0])
    todo = list(range(len(leaves)))
    lines = []
    maxn = maxodd = maxcand = 0
    while todo:
        cents = [mids[leaves[t]].mean(axis=0) for t in todo]
        j = int(np.argmin([np.hypot(*(c - cur)) for c in cents]))
        t = todo.pop(j)
        sub = [items[i] for i in leaves[t]]
        st = {}
        line = route_postman(sub, gray, K, opt, seg_units=None, stats=st, per=per, kstraight=kstraight,
                             entry=None if not lines else cur, dark=dark)
        maxn = max(maxn, st.get("nodes", 0))
        if stats is not None:
            for k_ in ("edges_total", "retraced_edges", "components", "edges_drawn"):
                stats["tile_" + k_ + "_max"] = max(stats.get("tile_" + k_ + "_max", 0), int(st.get(k_, 0)))
        maxodd = max(maxodd, st.get("odd", 0))
        maxcand = max(maxcand, st.get("cand_max", 0))
        if len(line):
            lines.append(line)
            cur = line[-1].astype(np.float64)
    if stats is not None:
        stats.update({"tiles": len(leaves), "tile_nodes_max": maxn, "tile_odd_max": maxodd, "tile_cand_max": maxcand})
    return np.vstack(lines)


def route_greedy(strokes, gray, K, opt, seg_units=None, reach_units=500.0, stats=None, grid_units=16.0):
    """A bounded-memory alternative without matching: walk the stroke graph (nodes =
    stroke ends merged within a pixel) like Hierholzer, always taking an undrawn edge
    at the current node; when none is left, go to the nearest node that still has one,
    either back along drawn ink (Dijkstra over drawn edges, cost 0.05 per pixel, up to
    `reach`) or by a straight join (cost: the paper it crosses + 0.05 per pixel),
    whichever is cheaper. Memory: the graph (node positions, edge ends, adjacency,
    drawn bits) and one Dijkstra's distances; no candidate lists."""
    import heapq
    from scipy.spatial import cKDTree
    paper_weight, time_weight = 1.0, 0.05
    seg = None if seg_units is None else seg_units * K
    reach = reach_units * K
    dark = ink_mask(gray, K, opt)
    H, W = gray.shape
    ends, polys = build_graph(strokes, seg)
    if not polys:
        return np.zeros((0, 2), np.float32)
    ends = np.array(ends, np.float64)
    u = V.Union(len(ends))
    for a, b in cKDTree(ends).query_pairs(r=1.0):
        u.join(a, b)
    roots = np.array([u.find(i) for i in range(len(ends))])
    uniq, node_of = np.unique(roots, return_inverse=True)
    N = len(uniq)
    pos = np.zeros((N, 2))
    np.add.at(pos, node_of, ends)
    pos /= np.bincount(node_of, minlength=N)[:, None]
    edges = [(int(node_of[2 * k]), int(node_of[2 * k + 1]), poly) for k, poly in enumerate(polys)]
    lens = [V.polylen(p) for _, _, p in edges]
    adj = [[] for _ in range(N)]
    for e, (a, b, _) in enumerate(edges):
        adj[a].append(e)
        if b != a:
            adj[b].append(e)
    drawn = bytearray(len(edges))
    left = [len(adj[v]) for v in range(N)]   # undrawn edges at each node
    for e, (a, b, _) in enumerate(edges):
        if a == b:
            left[a] -= 1   # a self-loop is listed once
    left = [0] * N
    for e, (a, b, _) in enumerate(edges):
        left[a] += 1
        if b != a:
            left[b] += 1
    remaining = len(edges)
    tree = cKDTree(pos)
    # start: the odd node nearest the border (or any node)
    deg = np.array([len(adj[v]) for v in range(N)])
    cand = np.nonzero(deg % 2)[0]
    if len(cand) == 0:
        cand = np.arange(N)
    bd = np.minimum.reduce([pos[cand, 0], pos[cand, 1], W - pos[cand, 0], H - pos[cand, 1]])
    cur = int(cand[int(np.argmin(bd))])
    out = [pos[cur].astype(np.float32)[None, :]]
    jumps_back = jumps_straight = 0

    def take(v, e):
        nonlocal remaining
        a, b, poly = edges[e]
        drawn[e] = 1
        remaining -= 1
        left[a] -= 1
        if b != a:
            left[b] -= 1
        out.append(poly if a == v else poly[::-1])
        return b if a == v else a

    while remaining:
        # follow undrawn edges; prefer one that does not end the walk early (an edge to
        # a node with more undrawn edges), as Fleury's rule would, cheaply
        while left[cur]:
            best = None
            for e in adj[cur]:
                if drawn[e]:
                    continue
                a, b, _ = edges[e]
                o = b if a == cur else a
                score = left[o] - (1 if o != cur else 0)
                if best is None or score > best[0]:
                    best = (score, e)
            cur = take(cur, best[1])
        if not remaining:
            break
        # nearest node with undrawn edges: along drawn ink...
        dist = {cur: 0.0}
        prev = {}
        heap = [(0.0, cur)]
        target = None
        while heap:
            dd, v = heapq.heappop(heap)
            if dd > dist.get(v, 1e18):
                continue
            if left[v]:
                target = (dd * time_weight, v)
                break
            if dd > reach:
                break
            for e in adj[v]:
                if not drawn[e]:
                    continue
                a, b, _ = edges[e]
                o = b if a == v else a
                nd = dd + lens[e]
                if nd < dist.get(o, 1e18):
                    dist[o] = nd
                    prev[o] = (v, e)
                    heapq.heappush(heap, (nd, o))
        # ...or straight, to one of the nearest nodes with undrawn edges
        kq = 16
        straight = None
        while straight is None:
            kk = min(kq, N)
            dists, idx = tree.query(pos[cur], k=kk)
            idx = np.atleast_1d(idx)
            c = [int(i) for i in idx if i < N and left[int(i)]]
            if c:
                pc, ln = V.paper(dark, np.repeat(pos[cur][None, :], len(c), 0), pos[c])
                cost = paper_weight * pc + time_weight * ln
                j = int(np.argmin(cost))
                straight = (float(cost[j]), c[j])
            elif kk >= N:
                break
            kq *= 4
        if target is not None and (straight is None or target[0] <= straight[0]):
            v = target[1]
            path = []
            while v != cur:
                pv, e = prev[v]
                path.append((pv, e))
                v = pv
            for pv, e in reversed(path):
                a, b, poly = edges[e]
                out.append(poly if a == pv else poly[::-1])
            cur = target[1]
            jumps_back += 1
        else:
            out.append(np.array([pos[cur], pos[straight[1]]], np.float32))
            cur = straight[1]
            jumps_straight += 1
    if stats is not None:
        stats.update({"nodes": N, "edges_drawn": len(edges), "odd": int(np.count_nonzero(deg % 2)), "jumps_back": jumps_back,
                      "jumps_straight": jumps_straight, "graph_points": sum(len(p) for p in polys)})
    line = np.vstack(out)
    keep = np.ones(len(line), bool)
    keep[1:] = np.any(np.abs(np.diff(line, axis=0)) > 1e-4, axis=1)
    return line[keep]


# ---- SVG -----------------------------------------------------------------------
def write_line_svg(path, line, w, h):
    parts = []
    s = np.asarray(line)
    for i in range(0, max(len(s) - 1, 0), MAX_SHAPE - 1):
        chunk = s[i:i + MAX_SHAPE]
        if len(chunk) < 2:
            continue
        parts.append('<path d="M' + " L".join(f"{x:.2f} {y:.2f}" for x, y in chunk) + '"/>')
    with open(path, "w") as f:
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" data-sot-order="as-written">\n')
        f.write('<g fill="none" stroke="#333">\n' + "\n".join(parts) + "\n</g>\n</svg>\n")


def write_strokes_svg(path, strokes, w, h):
    """Unordered strokes: the device's planner orders and joins them."""
    parts = []
    for st in strokes:
        st = np.asarray(st)
        if len(st) < 2:
            continue
        for i in range(0, len(st) - 1, 999):
            chunk = st[i:i + 1000]
            if len(chunk) >= 2:
                parts.append('<path d="M' + " L".join(f"{x:.2f} {y:.2f}" for x, y in chunk) + '"/>')
    with open(path, "w") as f:
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}">\n')
        f.write('<g fill="none" stroke="#333">\n' + "\n".join(parts) + "\n</g>\n</svg>\n")


# ---- one candidate ---------------------------------------------------------------
def make(job):
    """job: dict(pid, src, K, source, params, opt, svg). Returns stats."""
    t0 = time.time()
    opt = dict(DEFAULT_OPT)
    opt.update(job.get("opt", {}))
    gray, sinfo = source(job["pid"], job["src"], job["K"], job["source"])
    if job.get("quant8"):
        gray = (np.round(gray * 255) / 255).astype(np.float32)
    params = job["params"]
    if job.get("rule", "chosen") != "chosen":
        import rules as R
        params = R.make_rule(job["rule"], params)(gray, job["K"])
    stats = {"source": sinfo, "params": params, "w": gray.shape[1], "h": gray.shape[0]}
    if opt.get("srcblur") and params["method"] == "tone" and job["source"] in ("store", "frame", "frame112"):
        src = read_sotg(os.path.join(ROOT, "build", "gallery", f"{job['pid']}.gray"))
        if job["source"] == "frame":
            src = fit_to(src, 160 / 519)
        elif job["source"] == "frame112":
            src = fit_to(src, 112 / 519)
        strokes = method_tone_src(gray, params, job["K"], opt, stats, src)
    else:
        strokes = METHODS[params["method"]](gray, params, job["K"], opt, stats)
    stats["strokes"] = len(strokes)
    stats["stroke_points"] = int(sum(len(s) for s in strokes))
    t1 = time.time()
    h, w = gray.shape
    r = opt["route"]
    if r == "device":
        write_strokes_svg(job["svg"], strokes, w, h)
    else:
        if r == "postman":
            line = route_postman(strokes, gray, job["K"], opt, stats=stats)
        elif r == "postman_noseg":
            line = route_postman(strokes, gray, job["K"], opt, seg_units=None, stats=stats)
        elif r.startswith("tiled"):
            # tiled<cap>[p<per>]
            spec = r[5:]
            per = 12
            if "p" in spec:
                spec, pp = spec.split("p")
                per = int(pp)
            line = route_tiled(strokes, gray, job["K"], opt, cap=int(spec) if spec else 1024, per=per, kstraight=min(8, per), stats=stats)
        elif r.startswith("postmanp"):
            per = int(r[8:])
            line = route_postman(strokes, gray, job["K"], opt, seg_units=None, stats=stats, per=per, kstraight=min(8, per))
        elif r == "greedy":
            line = route_greedy(strokes, gray, job["K"], opt, stats=stats)
        elif r == "greedy_seg":
            line = route_greedy(strokes, gray, job["K"], opt, seg_units=12.0, stats=stats)
        else:
            raise ValueError(r)
        write_line_svg(job["svg"], line, w, h)
        stats["line_points"] = int(len(line))
    stats["t_strokes"] = round(t1 - t0, 2)
    stats["t_route"] = round(time.time() - t1, 2)
    return stats


# ---- scoring ------------------------------------------------------------------------
_REF = {}


def ref_mask(pid, src):
    """The picture's ink at K = 2 (vectorize.py's ink_mask of the original): where a line
    runs unseen. Used only to measure the paper a drawn path crosses."""
    if pid not in _REF:
        g = fit_to(V.load_gray(src), 2.0)
        dark = cv2.GaussianBlur(g, (0, 0), 1.0) < 0.6
        _REF[pid] = cv2.dilate(dark.astype(np.uint8), se(1.6)).astype(bool)
    return _REF[pid]


def paper_cm(pid, src, pts):
    """Length of the drawn path (drawing units, as planned by the device) over bare
    paper, in cm; segments on the border of the area (the way in) are left out."""
    m = ref_mask(pid, src)
    H2, W2 = m.shape
    Wu, Hu = W2 / 2.0, H2 / 2.0
    ox = 20 + (INNER[0] - Wu) / 2
    oy = 20 + (INNER[1] - Hu) / 2
    p = np.asarray(pts, np.float64)
    if len(p) < 2:
        return 0.0
    a, b = p[:-1], p[1:]
    inside = (a[:, 0] > 20) & (a[:, 0] < 539) & (a[:, 1] > 20) & (a[:, 1] < 368) & (b[:, 0] > 20) & (b[:, 0] < 539) & (b[:, 1] > 20) & (b[:, 1] < 368)
    L = np.hypot(*(b - a).T)
    total = 0.0
    for i in np.nonzero(inside & (L > 0))[0]:
        n = max(2, int(math.ceil(L[i] * 2)))
        t = np.linspace(0, 1, n)
        xs = (a[i, 0] + (b[i, 0] - a[i, 0]) * t - ox) * 2
        ys = (a[i, 1] + (b[i, 1] - a[i, 1]) * t - oy) * 2
        xi = np.clip(np.round(xs).astype(int), 0, W2 - 1)
        yi = np.clip(np.round(ys).astype(int), 0, H2 - 1)
        total += L[i] * float(np.mean(~m[yi, xi]))
    return total * 0.0256


def accuracy(r):
    p, rc = float(r["precision"]), float(r["recall"])
    f1 = 2 * p * rc / (p + rc) if p + rc > 0 else 0.0
    return 100 * (0.6 * f1 + 0.2 * float(r["tone"]) + 0.2 * float(r["structure"]))


def score(jobs, work):
    """jobs: list of (svg, original). Returns {svg: row} with accuracy and paper_cm."""
    os.makedirs(work, exist_ok=True)
    lst = os.path.join(work, "score_jobs.tsv")
    with open(lst, "w") as f:
        for s, o in jobs:
            f.write(f"{s}\t{o}\n")
    run = subprocess.run([LAB, "score-svg", "--jobs", lst], capture_output=True, text=True)
    if run.returncode != 0:
        raise SystemExit(run.stderr)
    lines = run.stdout.strip().split("\n")
    head = lines[0].split("\t")
    rows = {}
    for line in lines[1:]:
        r = dict(zip(head, line.split("\t")))
        rows[r["svg"]] = r
    dl = os.path.join(work, "dump_jobs.tsv")
    with open(dl, "w") as f:
        for s, o in jobs:
            f.write(f"{s}\t{s}.path\n")
    subprocess.run([DUMP, dl], check=True)
    for s, o in jobs:
        r = rows.get(s)
        if r is None:
            continue
        r["accuracy"] = accuracy(r) if r["ok"] == "1" else float("nan")
        try:
            txt = open(s + ".path").read().split("\n")
            if txt[0].startswith("ERROR"):
                r["paper_cm"] = float("nan")
                continue
            pts = [tuple(map(int, l.split())) for l in txt[1:] if l.strip()]
            pid = os.path.basename(os.path.dirname(s))
            r["paper_cm"] = paper_cm(pid, o, pts)
            os.remove(s + ".path")
        except FileNotFoundError:
            r["paper_cm"] = float("nan")
    return rows
