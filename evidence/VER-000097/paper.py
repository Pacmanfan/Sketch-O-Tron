#!/usr/bin/env python3
"""REQ-CHAT-20261205-017 step 6: the paper a planned path crosses, in cm.

The design report's measure (evidence/VER-000090/proto.py, paper_cm / ref_mask),
applied to the paths the C++ port plans (sot-art-lab score-lines --paths DIR):
the length of the path over bare paper, i.e. outside the original's ink at
K = 2 (vectorize.py's ink mask), segments on the border of the area (the way
in) left out.

    paper.py <jobs.tsv> <paths dir>     jobs: <stored> TAB <original> per line
prints: id TAB paper_cm, one per path file <id>.tier<N>.path in the directory

    --centred   reads the mask at the pixel that holds the point (floor), not
                the nearest pixel index (round, the report's measure, which looks
                a quarter unit right of and below the point)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "evidence", "VER-000090"))
import proto  # noqa: E402
import math  # noqa: E402

import numpy as np  # noqa: E402


def paper_cm_centred(pid, src, pts):
    """proto.paper_cm with the mask read at the pixel that holds the point."""
    m = proto.ref_mask(pid, src)
    H2, W2 = m.shape
    ox = 20 + (proto.INNER[0] - W2 / 2.0) / 2
    oy = 20 + (proto.INNER[1] - H2 / 2.0) / 2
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
        xi = np.clip(np.floor((a[i, 0] + (b[i, 0] - a[i, 0]) * t - ox) * 2).astype(int), 0, W2 - 1)
        yi = np.clip(np.floor((a[i, 1] + (b[i, 1] - a[i, 1]) * t - oy) * 2).astype(int), 0, H2 - 1)
        total += L[i] * float(np.mean(~m[yi, xi]))
    return total * 0.0256


def main():
    centred = "--centred" in sys.argv
    args = [a for a in sys.argv[1:] if a != "--centred"]
    jobs, paths = args[0], args[1]
    measure = paper_cm_centred if centred else proto.paper_cm
    originals = {}
    for line in open(jobs):
        f = line.rstrip("\n").split("\t")
        if len(f) >= 2:
            originals[os.path.basename(f[0]).split(".")[0]] = f[1]
    for name in sorted(os.listdir(paths)):
        if not name.endswith(".path"):
            continue
        pid = name.split(".")[0]
        txt = open(os.path.join(paths, name)).read().split("\n")
        if not txt or txt[0].startswith("ERROR"):
            print(f"{name[:-5]}\tnan")
            continue
        pts = [tuple(map(int, l.split())) for l in txt[1:] if l.strip()]
        print(f"{name[:-5]}\t{measure(pid, originals[pid], pts):.2f}")


if __name__ == "__main__":
    main()
