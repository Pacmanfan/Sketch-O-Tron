#!/usr/bin/env python3
"""Write a binary STL of the MCP23017 module placeholder.  Standard library only.

    python3 generate_stl.py                  # all three header variants
    python3 generate_stl.py --headers top    # one variant
    python3 generate_stl.py --set side_row_pin_count=12 --set pcb_thickness=1.2

Parameters live in module_geometry.py (edit there, or override with --set).
Units: mm.  Origin: PCB corner on the PCB bottom face, X = 21 mm side,
Y = 26 mm side, Z up.
"""
import argparse
import math
import os
import struct

from module_geometry import PARAMS, HEADER_CHOICES, build_parts, apply_overrides

HERE = os.path.dirname(os.path.abspath(__file__))
CIRCLE_SEGMENTS_PER_QUADRANT = 8


def box_tris(lo, hi):
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
         (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    quads = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4),
             (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    tris = []
    for a, b, c, d in quads:
        tris.append((v[a], v[b], v[c]))
        tris.append((v[a], v[c], v[d]))
    return tris


def pcb_tris(w, l, t, holes, hole_d):
    """Rectangular plate with optional round through holes, as one closed shell.

    The plate is cut into a rectangular grid; each hole sits alone in a square
    grid cell that is meshed as a ring, every other cell is a plain quad."""
    if not holes:
        return box_tris((0.0, 0.0, 0.0), (w, l, t))

    r = hole_d / 2.0
    cells = []
    for (cx, cy) in holes:
        h = min(r + 1.0, cx, w - cx, cy, l - cy)
        if h <= r + 0.1:
            raise ValueError("mount hole at (%g, %g) is too close to the PCB edge"
                             % (cx, cy))
        cells.append((cx, cy, h))

    def uniq(vals):
        out = []
        for v in sorted(vals):
            if not out or v - out[-1] > 1e-9:
                out.append(v)
        return out

    xs = uniq([0.0, w] + [c[0] - c[2] for c in cells] + [c[0] + c[2] for c in cells])
    ys = uniq([0.0, l] + [c[1] - c[2] for c in cells] + [c[1] + c[2] for c in cells])
    for (cx, cy, h) in cells:
        if (any(cx - h + 1e-9 < x < cx + h - 1e-9 for x in xs)
                or any(cy - h + 1e-9 < y < cy + h - 1e-9 for y in ys)):
            raise ValueError("mount holes are too close together / misaligned for "
                             "the simple STL mesher; use the STEP or OpenSCAD route")

    def snap(v, grid):
        return min(grid, key=lambda g: abs(g - v))

    hole_at = {}
    for (cx, cy, h) in cells:
        hole_at[(xs.index(snap(cx - h, xs)), ys.index(snap(cy - h, ys)))] = (cx, cy)

    tris = []

    def face(a, b, c):  # a, b, c are (x, y), counter-clockwise seen from +Z
        tris.append(((a[0], a[1], t), (b[0], b[1], t), (c[0], c[1], t)))
        tris.append(((a[0], a[1], 0.0), (c[0], c[1], 0.0), (b[0], b[1], 0.0)))

    m = CIRCLE_SEGMENTS_PER_QUADRANT
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            x0, x1, y0, y1 = xs[i], xs[i + 1], ys[j], ys[j + 1]
            if (i, j) not in hole_at:
                face((x0, y0), (x1, y0), (x1, y1))
                face((x0, y0), (x1, y1), (x0, y1))
                continue
            cx, cy = hole_at[(i, j)]
            corners = [(x1, y1), (x0, y1), (x0, y0), (x1, y0)]
            ring = []
            for k in range(4 * m):
                a = math.radians(45.0 + 90.0 * k / m)
                ring.append((cx + r * math.cos(a), cy + r * math.sin(a)))
            for k in range(4):
                c0, c1 = corners[k], corners[(k + 1) % 4]
                arc = [ring[(k * m + s) % (4 * m)] for s in range(m + 1)]
                mid = m // 2
                for s in range(mid):
                    face(c0, arc[s + 1], arc[s])
                face(c0, c1, arc[mid])
                for s in range(mid, m):
                    face(c1, arc[s + 1], arc[s])
            for k in range(4 * m):  # hole wall, normal towards the hole axis
                q0, q1 = ring[k], ring[(k + 1) % (4 * m)]
                tris.append(((q1[0], q1[1], 0.0), (q0[0], q0[1], 0.0), (q0[0], q0[1], t)))
                tris.append(((q1[0], q1[1], 0.0), (q0[0], q0[1], t), (q1[0], q1[1], t)))

    def wall(a, b):  # a -> b runs counter-clockwise round the outline
        tris.append(((a[0], a[1], 0.0), (b[0], b[1], 0.0), (b[0], b[1], t)))
        tris.append(((a[0], a[1], 0.0), (b[0], b[1], t), (a[0], a[1], t)))

    for i in range(len(xs) - 1):
        wall((xs[i], 0.0), (xs[i + 1], 0.0))
        wall((xs[i + 1], l), (xs[i], l))
    for j in range(len(ys) - 1):
        wall((w, ys[j]), (w, ys[j + 1]))
        wall((0.0, ys[j + 1]), (0.0, ys[j]))
    return tris


def model_tris(p):
    parts, warnings = build_parts(p)
    tris = pcb_tris(p["pcb_width"], p["pcb_length"], p["pcb_thickness"],
                    p["mount_holes"], p["mount_hole_diameter"])
    for _name, _kind, (lo, hi) in parts:
        tris.extend(box_tris(lo, hi))
    return tris, warnings


def write_binary_stl(path, tris, title):
    with open(path, "wb") as f:
        f.write(title.encode("ascii")[:80].ljust(80, b" "))
        f.write(struct.pack("<I", len(tris)))
        for a, b, c in tris:
            ux, uy, uz = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            vx, vy, vz = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
            n = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
            ln = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1.0
            f.write(struct.pack("<12fH", n[0] / ln, n[1] / ln, n[2] / ln,
                                *a, *b, *c, 0))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--headers", choices=HEADER_CHOICES + ("all",), default="all")
    ap.add_argument("--set", action="append", metavar="NAME=VALUE",
                    help="override a parameter from module_geometry.PARAMS")
    ap.add_argument("--outdir", default=HERE)
    args = ap.parse_args()

    base = apply_overrides(PARAMS, args.set)
    variants = HEADER_CHOICES if args.headers == "all" else (args.headers,)
    for variant in variants:
        p = dict(base, headers=variant)
        tris, warnings = model_tris(p)
        for wmsg in warnings:
            print("WARNING:", wmsg)
        path = os.path.join(args.outdir, "mcp23017_module_headers-%s.stl" % variant)
        write_binary_stl(path, tris, "MCP23017 module placeholder, headers=%s, mm" % variant)
        print("wrote %s (%d triangles)" % (path, len(tris)))


if __name__ == "__main__":
    main()
