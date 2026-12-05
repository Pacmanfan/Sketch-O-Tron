#!/usr/bin/env python3
"""Original artwork of the built-in gallery (REQ-CHAT-20261205-008, ADR-000212).

Writes, deterministically:

* vector/*.svg     native vector artwork: calibration and test charts, a
                   mandala, an optical illusion, a spirograph and the F-1 jet;
* generated/*.png  generated pictures of the Algorithm Showcase: a shaded
                   sphere, clouds and a brick wall.

All of it is the project's own work (no third-party material). The gallery
builder (tools/gallery/build_gallery.py) rasterizes the SVGs; on the device
every picture goes through the normal import and conversion.

    python3 examples/gallery/make_art.py
"""
import math
import os
import random

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 450, 300          # 3:2, close to the drawing area inside the margin (519 x 348)
INK = "#111"


def svg(name, body, w=W, h=H):
    os.makedirs(os.path.join(HERE, "vector"), exist_ok=True)
    with open(os.path.join(HERE, "vector", name + ".svg"), "w") as f:
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">\n'
                f'<rect width="{w}" height="{h}" fill="#fff"/>\n{body}</svg>\n')


def png(name, arr):
    os.makedirs(os.path.join(HERE, "generated"), exist_ok=True)
    Image.fromarray(np.clip(arr * 255 + 0.5, 0, 255).astype(np.uint8), "L").save(os.path.join(HERE, "generated", name + ".png"), optimize=True)


def f(v):
    return f"{v:.1f}".rstrip("0").rstrip(".")


# ---- Calibration & Test -------------------------------------------------------------------

def cal_lines():
    # Left: horizontal lines, right: vertical lines, each group closer than the last.
    out = []
    y = 20
    for gap in (16, 12, 9, 7, 5):
        for _ in range(4):
            out.append(f'<line x1="20" y1="{y}" x2="210" y2="{y}" stroke="{INK}" stroke-width="2.5"/>')
            y += gap
        y += 18
    x = 240
    for gap in (16, 12, 9, 7, 5):
        for _ in range(4):
            out.append(f'<line x1="{x}" y1="20" x2="{x}" y2="280" stroke="{INK}" stroke-width="2.5"/>')
            x += gap
        x += 12
    svg("cal-lines", "\n".join(out) + "\n")


def cal_circles():
    out = [f'<circle cx="225" cy="150" r="{r}" fill="none" stroke="{INK}" stroke-width="3"/>' for r in range(14, 141, 14)]
    out.append(f'<circle cx="225" cy="150" r="4" fill="{INK}"/>')
    svg("cal-circles", "\n".join(out) + "\n")


def cal_checker():
    s = 37.5
    out = [f'<rect x="{f(c * s)}" y="{f(r * s)}" width="{s}" height="{s}" fill="{INK}"/>'
           for r in range(8) for c in range(12) if (r + c) % 2 == 0]
    svg("cal-checker", "\n".join(out) + "\n")


def cal_gradient():
    out = ['<defs><linearGradient id="g" x1="0" x2="1" y1="0" y2="0">'
           '<stop offset="0" stop-color="#000"/><stop offset="1" stop-color="#fff"/></linearGradient></defs>',
           '<rect x="15" y="20" width="420" height="120" fill="url(#g)"/>']
    for i in range(10):   # ten steps, black to white
        v = round(255 * i / 9)
        out.append(f'<rect x="{15 + i * 42}" y="160" width="42" height="120" fill="rgb({v},{v},{v})"/>')
    out.append(f'<rect x="15" y="160" width="420" height="120" fill="none" stroke="{INK}" stroke-width="2"/>')
    svg("cal-gradient", "\n".join(out) + "\n")


def cal_resolution():
    # A Siemens star (left) and bar groups (right) whose bars are 1, 1.5, 2, 3 and 4 pixels
    # of the stored 160-pixel picture wide (2.8 SVG units per stored pixel).
    out = []
    cx, cy, r, n = 120, 150, 110, 36
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 0.5) / n
        out.append(f'<path d="M{cx} {cy} L{f(cx + r * math.cos(a0))} {f(cy + r * math.sin(a0))} '
                   f'A{r} {r} 0 0 1 {f(cx + r * math.cos(a1))} {f(cy + r * math.sin(a1))} Z" fill="{INK}"/>')
    out.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="{INK}" stroke-width="2"/>')
    x, unit = 255, 450 / 160
    for px in (4, 3, 2, 1.5, 1):
        bw = px * unit
        for k in range(3):
            out.append(f'<rect x="{f(x + 2 * k * bw)}" y="30" width="{f(bw)}" height="110" fill="{INK}"/>')
        for k in range(3):   # the same, horizontal
            out.append(f'<rect x="{f(x)}" y="{f(160 + 2 * k * bw)}" width="{f(5 * bw)}" height="{f(bw)}" fill="{INK}"/>')
        x += 6 * bw + 12
    svg("cal-resolution", "\n".join(out) + "\n")


def cal_alignment():
    out = [f'<rect x="12" y="12" width="426" height="276" fill="none" stroke="{INK}" stroke-width="3"/>',
           f'<line x1="12" y1="12" x2="438" y2="288" stroke="{INK}" stroke-width="2"/>',
           f'<line x1="438" y1="12" x2="12" y2="288" stroke="{INK}" stroke-width="2"/>',
           f'<line x1="225" y1="12" x2="225" y2="288" stroke="{INK}" stroke-width="2"/>',
           f'<line x1="12" y1="150" x2="438" y2="150" stroke="{INK}" stroke-width="2"/>',
           f'<circle cx="225" cy="150" r="120" fill="none" stroke="{INK}" stroke-width="3"/>']
    for s in (40, 80, 160):
        out.append(f'<rect x="{225 - s / 2}" y="{150 - s / 2}" width="{s}" height="{s}" fill="none" stroke="{INK}" stroke-width="2.5"/>')
    for (x, y, dx, dy) in ((24, 24, 1, 1), (426, 24, -1, 1), (24, 276, 1, -1), (426, 276, -1, -1)):
        out.append(f'<path d="M{x} {y + 30 * dy} L{x} {y} L{x + 30 * dx} {y}" fill="none" stroke="{INK}" stroke-width="5"/>')
    svg("cal-alignment", "\n".join(out) + "\n")


# ---- Vector artwork -----------------------------------------------------------------------

def mandala():
    cx, cy = 225, 150
    out = [f'<circle cx="{cx}" cy="{cy}" r="140" fill="none" stroke="{INK}" stroke-width="3"/>',
           f'<circle cx="{cx}" cy="{cy}" r="12" fill="{INK}"/>']
    rings = [(8, 30, 16, 7, True), (12, 58, 20, 8, False), (16, 88, 22, 9, True), (24, 118, 18, 7, False)]
    for n, rad, length, width, filled in rings:
        for i in range(n):
            a = 360 * (i + (0.5 if n % 16 == 0 else 0)) / n
            out.append(f'<ellipse cx="{cx}" cy="{cy - rad}" rx="{width}" ry="{length}" transform="rotate({f(a)} {cx} {cy})" '
                       f'fill="{INK if filled else "none"}" stroke="{INK}" stroke-width="2.5"/>')
        out.append(f'<circle cx="{cx}" cy="{cy}" r="{rad + length + 3}" fill="none" stroke="{INK}" stroke-width="1.5"/>')
    for i in range(48):   # dots on the rim
        a = 2 * math.pi * i / 48
        out.append(f'<circle cx="{f(cx + 140 * math.cos(a))}" cy="{f(cy + 140 * math.sin(a))}" r="3.5" fill="{INK}"/>')
    svg("mandala", "\n".join(out) + "\n")


def cafe_wall():
    # The cafe wall illusion: straight mortar lines that look tilted.
    out = []
    tile, rows = 37.5, 8
    for r in range(rows):
        shift = [0, 9, 18, 9][r % 4]
        y = r * tile
        for c in range(-1, 13):
            if c % 2 == 0:
                out.append(f'<rect x="{f(c * tile + shift)}" y="{f(y)}" width="{tile}" height="{tile}" fill="{INK}"/>')
        out.append(f'<rect x="0" y="{f(y + tile - 1.5)}" width="450" height="3" fill="#888"/>')
    svg("cafe-wall", "\n".join(out) + "\n")


def spirograph():
    # A hypotrochoid, R = 13, r = 8, d = 10: thirteen loops in one closed curve.
    R, r, d = 13.0, 8.0, 10.0
    s = 138.0 / (R - r + d)
    pts = []
    n = 8 * 360
    for i in range(n + 1):
        t = 2 * math.pi * 8 * i / n
        x = (R - r) * math.cos(t) + d * math.cos((R - r) / r * t)
        y = (R - r) * math.sin(t) - d * math.sin((R - r) / r * t)
        pts.append(f"{f(225 + s * x)},{f(150 + s * y)}")
    svg("spirograph", f'<polyline points="{" ".join(pts)}" fill="none" stroke="{INK}" stroke-width="2"/>\n')


def f1_jet():
    # A swept-wing jet fighter seen from above, nose to the right (the owner's "F-1 jet").
    body = """<g stroke="#111" stroke-width="3" stroke-linejoin="round">
<path d="M262 134 L196 40 L172 40 L186 134 Z" fill="#9a9a9a"/>
<path d="M262 166 L196 260 L172 260 L186 166 Z" fill="#9a9a9a"/>
<path d="M102 136 L70 92 L54 92 L62 136 Z" fill="#9a9a9a"/>
<path d="M102 164 L70 208 L54 208 L62 164 Z" fill="#9a9a9a"/>
<path d="M420 150 L372 139 L320 133 L150 132 L70 136 L44 140 L44 160 L70 164 L150 168 L320 167 L372 161 Z" fill="#c8c8c8"/>
<rect x="290" y="124" width="26" height="10" fill="#555"/>
<rect x="290" y="166" width="26" height="10" fill="#555"/>
<ellipse cx="344" cy="150" rx="30" ry="9" fill="#222"/>
<rect x="34" y="141" width="12" height="8" fill="#333"/>
<rect x="34" y="151" width="12" height="8" fill="#333"/>
</g>
<g fill="none" stroke="#111" stroke-width="1.5">
<line x1="150" y1="150" x2="70" y2="150" stroke-width="5"/>
<line x1="240" y1="133" x2="240" y2="167"/>
<line x1="150" y1="133" x2="150" y2="167"/>
<line x1="372" y1="139" x2="372" y2="161"/>
</g>
<ellipse cx="352" cy="147" rx="12" ry="3" fill="#ddd"/>
<circle cx="204" cy="86" r="13" fill="#111"/>
<circle cx="204" cy="214" r="13" fill="#111"/>
"""
    svg("f1-jet", body)


# ---- Generated pictures (Algorithm Showcase) ----------------------------------------------

def shaded_sphere():
    h, w = 320, 480
    y, x = np.mgrid[0:h, 0:w].astype(float)
    cx, cy, r = w * 0.5, h * 0.46, h * 0.36
    v = 0.93 - 0.10 * y / h
    sx, sy = (x - cx - r * 0.25) / (r * 1.25), (y - cy - r * 1.02) / (r * 0.22)
    sh = sx * sx + sy * sy
    v = np.where(sh < 1, v * (0.45 + 0.55 * sh), v)
    dx, dy = (x - cx) / r, (y - cy) / r
    d2 = dx * dx + dy * dy
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    light = np.clip(-0.5 * dx - 0.55 * dy + 0.67 * nz, 0, 1)
    v = np.where(d2 < 1, 0.08 + 0.9 * light * light, v)
    png("shaded-sphere", v)


def value_noise(h, w, cells, rng):
    g = rng.random((cells + 1, int(cells * w / h) + 2))
    y = np.linspace(0, cells, h, endpoint=False)
    x = np.linspace(0, cells * w / h, w, endpoint=False)
    y0, x0 = np.floor(y).astype(int), np.floor(x).astype(int)
    fy, fx = (y - y0)[:, None], (x - x0)[None, :]
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    a, b = g[y0][:, x0], g[y0][:, x0 + 1]
    c, d = g[y0 + 1][:, x0], g[y0 + 1][:, x0 + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def clouds():
    h, w = 320, 480
    rng = np.random.default_rng(20261205)
    n = sum(value_noise(h, w, 3 * 2 ** o, rng) * 0.5 ** o for o in range(6)) / 1.97
    y = np.mgrid[0:h, 0:w][0] / h
    cover = np.clip((n - 0.47) * 6.0, 0, 1)                             # soft-edged cloud shapes
    sky = 0.30 + 0.35 * y                                               # deep sky at the top, lighter at the horizon
    shade = 0.97 - 0.30 * np.clip((0.75 - n) * 2.5, 0, 1)               # bright tops, grey undersides
    png("clouds", sky * (1 - cover) + shade * cover)


def brick_wall():
    h, w = 320, 480
    rng = random.Random(7)
    a = np.full((h, w), 0.86)                                           # mortar
    bh, bw, m = 32, 72, 5
    for row in range(h // bh + 1):
        off = (bw // 2) * (row % 2)
        for col in range(-1, w // bw + 2):
            x0, y0 = col * bw - off + m // 2, row * bh + m // 2
            tone = 0.30 + 0.25 * rng.random()
            x1, y1 = max(x0, 0), max(y0, 0)
            x2, y2 = min(x0 + bw - m, w), min(y0 + bh - m, h)
            if x2 > x1 and y2 > y1:
                a[y1:y2, x1:x2] = tone
                a[y1:min(y1 + 3, y2), x1:x2] += 0.12                    # lit top edge
    tex = np.random.default_rng(3).random((h, w)) * 0.06
    png("brick-wall", np.clip(a + tex - 0.03, 0, 1))


def main():
    for fn in (cal_lines, cal_circles, cal_checker, cal_gradient, cal_resolution, cal_alignment,
               mandala, cafe_wall, spirograph, f1_jet, shaded_sphere, clouds, brick_wall):
        fn()
    print("vector:", sorted(os.listdir(os.path.join(HERE, "vector"))))
    print("generated:", sorted(os.listdir(os.path.join(HERE, "generated"))))


if __name__ == "__main__":
    main()
