#!/usr/bin/env python3
"""Fixtures for tests/unit/test_line_route.cpp: what the Python prototype's postman
route (evidence/VER-000090/proto.py route_postman, seg None, as route_tiled calls it
for one tile) makes of the strokes of tests/unit/line_drawing/fixtures.txt
(REQ-CHAT-20261205-017, ADR-000215 stage D).

    python3 tests/unit/line_route/make_fixtures.py     rewrites fixtures.txt

The strokes are rounded to 1/8 pixel first, as the stroke IR stores them. Where the
prototype's libraries leave an order to their implementation, this script fixes it
the way the C++ port does, so that the two can be compared point for point:

  * ends merged within 1 px: a merged node's root is its smallest end (union by the
    smaller root; the partition is the same in any order),
  * nearest neighbours: by (distance, index) (cKDTree's order of equal distances is
    its traversal's),
  * the per nearest retrace candidates: by (distance, index) (np.argpartition's
    order of equal distances is introselect's),
  * Dijkstra: nodes settled by (distance, index), a predecessor replaced only by a
    strictly shorter way (scipy's order of equal distances is its heap's).

One change is the port's own: a node's position (the mean of its ends) is kept in
single precision (8 bytes a node on the device instead of 16); the prototype's
route_postman is run with that one line added. Everything else is the prototype's
code as it is.
"""
import heapq
import os
import sys

import numpy as np
import scipy.sparse.csgraph
import scipy.spatial

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "evidence", "VER-000090"))
sys.path.insert(0, os.path.join(ROOT, "tools", "vectorize"))
import vectorize as V  # noqa: E402
import proto as P  # noqa: E402


# ---- the fixed orders ------------------------------------------------------------------

def _join_min_root(self, a, b):
    a, b = self.find(a), self.find(b)
    if a == b:
        return False
    if a < b:
        self.p[b] = a
    else:
        self.p[a] = b
    return True


class BruteTree:
    def __init__(self, data):
        self.d = np.asarray(data, np.float64).reshape(-1, 2)

    def query(self, x, k=1):
        x = np.asarray(x, np.float64)
        single = x.ndim == 1
        x = np.atleast_2d(x)
        D = np.hypot(x[:, None, 0] - self.d[None, :, 0], x[:, None, 1] - self.d[None, :, 1])
        idx = np.argsort(D, axis=1, kind="stable")[:, :k]
        dist = np.take_along_axis(D, idx, axis=1)
        if k == 1:
            dist, idx = dist[:, 0], idx[:, 0]
        if single:
            dist, idx = dist[0], idx[0]
        return dist, idx

    def query_pairs(self, r):
        out = set()
        n = len(self.d)
        for i in range(n):
            dd = np.hypot(self.d[i + 1:, 0] - self.d[i, 0], self.d[i + 1:, 1] - self.d[i, 1])
            for j in np.nonzero(dd <= r)[0].tolist():
                out.add((i, i + 1 + j))
        return out


def det_dijkstra(G, indices, limit=np.inf, return_predecessors=False, directed=True):
    G = G.tocsr()
    N = G.shape[0]
    src = np.atleast_1d(np.asarray(indices))
    dist = np.full((len(src), N), np.inf)
    pred = np.full((len(src), N), -9999, dtype=np.int32)
    for r, s in enumerate(src.tolist()):
        d = dist[r]
        d[s] = 0.0
        done = np.zeros(N, bool)
        heap = [(0.0, s)]
        while heap:
            du, u = heapq.heappop(heap)
            if done[u]:
                continue
            done[u] = True
            for k in range(G.indptr[u], G.indptr[u + 1]):
                v = int(G.indices[k])
                nd = du + float(G.data[k])
                if nd <= limit and nd < d[v]:
                    d[v] = nd
                    pred[r, v] = u
                    heapq.heappush(heap, (nd, v))
    if return_predecessors:
        return dist, pred
    return dist


def stable_argpartition(a, kth, axis=-1):
    return np.argsort(a, axis=axis, kind="stable")


def _route_postman_float_nodes():
    import inspect
    src = inspect.getsource(P.route_postman)
    line = "    pos /= np.bincount(node_of, minlength=N)[:, None]\n"
    assert line in src
    src = src.replace(line, line + "    pos = pos.astype(np.float32).astype(np.float64)\n")
    ns = {}
    exec(compile(src, P.__file__, "exec"), P.__dict__, ns)
    return ns["route_postman"]


V.Union.join = _join_min_root
scipy.spatial.cKDTree = BruteTree
scipy.sparse.csgraph.dijkstra = det_dijkstra
np.argpartition = stable_argpartition


# ---- the input: the strokes and the ink map of the line drawing fixture ------------------

def load_line_drawing_case():
    with open(os.path.join(ROOT, "tests", "unit", "line_drawing", "fixtures.txt")) as f:
        lines = f.read().split("\n")
    i = next(k for k, l in enumerate(lines) if l.startswith("case "))
    hdr = lines[i].split()
    w, h, cell = int(hdr[4]), int(hdr[5]), int(hdr[7])
    j = next(k for k in range(i, len(lines)) if lines[k].startswith("ink "))
    gw, gh = int(lines[j].split()[1]), int(lines[j].split()[2])
    grid = np.zeros((gh, gw), bool)
    for y in range(gh):
        row = lines[j + 1 + y]
        for x in range(gw):
            grid[y, x] = bool((int(row[x // 4], 16) >> (x % 4)) & 1)
    dark = np.repeat(np.repeat(grid, cell, 0), cell, 1)[:h, :w]
    j = next(k for k in range(i, len(lines)) if lines[k].startswith("strokes "))
    n = int(lines[j].split()[1])
    strokes = []
    for k in range(n):
        v = lines[j + 1 + k].split()
        m = int(v[0])
        pts = np.array([float(t) for t in v[1:1 + 2 * m]], np.float64).reshape(m, 2)
        strokes.append(np.round(pts * 8.0) / 8.0)
    return w, h, cell, grid, dark, strokes


def main():
    route_postman = _route_postman_float_nodes()
    w, h, cell, grid, dark, strokes = load_line_drawing_case()
    out = ["# tests/unit/line_route/fixtures.txt - generated by make_fixtures.py; do not edit",
           f"frame {w} {h} {cell} {grid.shape[1]} {grid.shape[0]}"]
    for r in grid:
        out.append("".join("1" if v else "0" for v in r))
    out.append(f"strokes {len(strokes)}")
    for s in strokes:
        out.append(" ".join([str(len(s))] + [str(int(round(v * 8))) for pt in s for v in pt]))
    gray = np.zeros((h, w), np.float32)
    cases = [("all_per4", None, 4, None), ("first200_per2_entry", 200, 2, (60.5, 40.25)),
             ("hatch_per2_entry", (300, 654), 2, (0.0, 0.0))]
    for name, sub, per, entry in cases:
        if sub is None:
            idx = list(range(len(strokes)))
        elif isinstance(sub, tuple):
            idx = list(range(sub[0], sub[1]))
        else:
            idx = list(range(sub))
        st = {}
        line = route_postman([strokes[i].astype(np.float32) for i in idx], gray, 1.0, {}, seg_units=None, stats=st,
                               per=per, kstraight=min(8, per), entry=entry, dark=dark)
        ent = "-" if entry is None else f"{entry[0]} {entry[1]}"
        out.append(f"case {name} {idx[0]} {len(idx)} {per} {ent}")
        out.append("stats " + " ".join(f"{k}={st[k]}" for k in ("nodes", "edges_drawn", "edges_total", "components", "odd",
                                                                   "retraced_edges")))
        out.append(f"line {len(line)}")
        for k in range(0, len(line), 8):
            out.append(" ".join(f"{v:.4f}" for pt in line[k:k + 8] for v in pt))
        print(name, len(idx), "strokes:", st, "line", len(line))
    with open(os.path.join(HERE, "fixtures.txt"), "w") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
