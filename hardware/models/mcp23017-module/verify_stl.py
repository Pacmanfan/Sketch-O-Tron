#!/usr/bin/env python3
"""Check binary STL files: bounding box, PCB footprint, closedness, volume.
Standard library only.

    python3 verify_stl.py                 # all mcp23017_module_*.stl here
    python3 verify_stl.py some_file.stl

"Closed" means: every directed edge a->b is matched by exactly one b->a, i.e.
every edge is shared by exactly two triangles with consistent winding.
The PCB footprint is measured from the vertices lying on the plane z = 0.
"""
import glob
import os
import struct
import sys
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))


def read_binary_stl(path):
    with open(path, "rb") as f:
        data = f.read()
    (count,) = struct.unpack_from("<I", data, 80)
    if len(data) != 84 + 50 * count:
        raise ValueError("%s: size does not match a binary STL" % path)
    tris = []
    for i in range(count):
        v = struct.unpack_from("<12f", data, 84 + 50 * i)
        tris.append((v[3:6], v[6:9], v[9:12]))
    return tris


def check(path):
    tris = read_binary_stl(path)
    pts = [v for t in tris for v in t]
    lo = [min(p[k] for p in pts) for k in range(3)]
    hi = [max(p[k] for p in pts) for k in range(3)]
    z0 = [p for p in pts if p[2] == 0.0]
    foot = [max(p[k] for p in z0) - min(p[k] for p in z0) for k in range(2)]

    edges = Counter()
    volume = 0.0
    degenerate = 0
    for a, b, c in tris:
        if a == b or b == c or a == c:
            degenerate += 1
        for e in ((a, b), (b, c), (c, a)):
            edges[e] += 1
        volume += (a[0] * (b[1] * c[2] - b[2] * c[1])
                   - a[1] * (b[0] * c[2] - b[2] * c[0])
                   + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6.0
    bad = sum(1 for (a, b), n in edges.items() if n != 1 or edges.get((b, a), 0) != 1)

    print(os.path.basename(path))
    print("  triangles        : %d (degenerate: %d)" % (len(tris), degenerate))
    print("  bbox min         : %.4f %.4f %.4f" % tuple(lo))
    print("  bbox max         : %.4f %.4f %.4f" % tuple(hi))
    print("  bbox size        : %.4f x %.4f x %.4f" % tuple(h - l for h, l in zip(hi, lo)))
    print("  PCB footprint z=0: %.4f x %.4f" % tuple(foot))
    print("  non-manifold edges: %d  -> %s" % (bad, "CLOSED" if bad == 0 else "NOT CLOSED"))
    print("  enclosed volume  : %.3f mm^3" % volume)
    return bad == 0 and degenerate == 0


def main():
    paths = sys.argv[1:] or sorted(glob.glob(os.path.join(HERE, "mcp23017_module_*.stl")))
    ok = all([check(p) for p in paths])
    sys.exit(0 if ok and paths else 1)


if __name__ == "__main__":
    main()
