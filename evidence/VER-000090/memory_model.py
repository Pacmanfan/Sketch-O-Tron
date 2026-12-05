#!/usr/bin/env python3
"""REQ-CHAT-20261205-017 design stage: the device memory of each stage of the on-device
line drawing, per tier. ESTIMATE: the counts (graph sizes, chain lengths, strokes) are the
maxima measured by the prototype over the 24 pictures (results/tiers.tsv); the bytes per
item are the planned C++ layouts written below, not measured on the board."""
import csv, json, math, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "results")
W_UNITS, H_UNITS = 519, 348
TIERS = [
    ("Tier 1", "K1.000-frame-toneA-tiled1024p4-grid2", 1.0, 2),
    ("Tier 2", "K1.000-frame-toneA-tiled384p2-grid2", 1.0, 2),
    ("Tier 3", "K0.750-frame-toneA-tiled384p2-grid4", 0.75, 4),
    ("Tier 4", "K0.500-frame-toneA-tiled256p2-grid4", 0.5, 4),
    ("Tier 5", "K0.308-frame-toneA-tiled64p2-grid8", 0.308, 8),
]
SPACING, LEVELS_ANGLES = 3.4, (45, 105)
SRC_W, SRC_H = 160, 107          # the framed working canvas (resident, outside the budget)

def mx(label, key):
    rs = [r for f in ("tiers.tsv", "tiers_low.tsv") for r in csv.DictReader(open(os.path.join(R, f)), delimiter="\t") if r["label"] == label]
    return max(json.loads(r["stats"]).get(key, 0) for r in rs)

def kb(b):
    return b / 1024.0

rows = []
for name, label, K, cell in TIERS:
    w, h = math.ceil(W_UNITS * K), math.ceil(H_UNITS * K)
    row = (w + 7) // 8
    bitset = row * h
    sc = w / SRC_W
    # A: XDoG. Two separable blurs on the 160 px canvas in bands: for each blur a ring of
    # (2R+1) horizontally blurred rows (R = ceil(3 sigma) source px, 16-bit) and two
    # output rows for the bilinear step; then the edge bitset at K.
    s1 = 1.2 * K / sc
    R2 = max(1, math.ceil(3 * s1 * 1.6))
    band = 2 * ((2 * R2 + 1) * SRC_W * 2 + 2 * SRC_W * 2)
    A = bitset + band + 2 * w            # + one 16-bit DoG row
    # B: Zhang-Suen in place (three row copies) and the read-only tracer: the chain
    # buffer (longest chain measured, int16 x,y = 4 B a point), smoothing in place,
    # Douglas-Peucker keep bits and stack, the stroke IR write buffer (1 KB).
    chain = mx(label, "chain_px_max")
    B = bitset + 3 * row + chain * 4 + chain // 8 + 64 * 4 + 1024
    # C: tone hatching per level, streamed: the blurred tone field at 160 px in a band,
    # the mask ring of A+1 rows (islands under A = (2 spacings)^2 px span < A rows),
    # the bounded fill's list (< A entries, 4 B), per hatch line its open run and last
    # end (16 B), the IR write buffer.
    A_isl = math.ceil((SPACING * K * 2) ** 2)
    lines = max(math.ceil((w * abs(math.sin(math.radians(a))) + h * abs(math.cos(math.radians(a)))) / (SPACING * K)) for a in LEVELS_ANGLES)
    Cst = 5 * SRC_W * 2 + 2 * SRC_W * 2 + (A_isl + 1) * row + A_isl * 4 + lines * 16 + 1024
    # D: tiled postman, one tile at a time (counts: measured maxima of any tile).
    N = mx(label, "tile_nodes_max"); odd = mx(label, "tile_odd_max"); E = mx(label, "tile_edges_total_max")
    S = mx(label, "tile_edges_drawn_max"); comps = mx(label, "tile_components_max"); cand = mx(label, "tile_cand_max")
    gw, gh = math.ceil(W_UNITS / cell), math.ceil(H_UNITS / cell)
    inkmap = (gw * gh + 7) // 8
    nodes = 8 * N                 # x, y int16; degree, flags; adjacency head uint16
    edges = 10 * E                # a, b, ref, nextA, nextB (uint16)
    strokes = 6 * S               # stroke IR offset uint32 + flags/length
    grid = 2 * 1024 + 2 * N       # 32 x 32 spatial cells + next per node
    mst = 2 * N + 8 * comps       # union-find + cheapest join per component (Boruvka)
    pairing = 8 * cand + 6 * N + 6 * E + 8 * (odd // 2)   # candidates, Dijkstra dist/prev + heap, pairs
    euler = (E + 7) // 8 + 4 * E  # used bits, stack + walk
    # the same matching without the candidate list: each odd node's candidates are made
    # in cost order when needed, and a heap of odd nodes (one pending candidate each)
    # merges them: the pairs are those of the sorted list
    lazy = 12 * odd + 6 * N + 6 * E + 8 * (odd // 2) + 64
    Dlist = inkmap + nodes + edges + strokes + grid + max(mst, pairing, euler)
    D = inkmap + nodes + edges + strokes + grid + max(mst, lazy, euler)
    rows.append((name, K, w, h, bitset, A, B, Cst, D, inkmap, N, odd, E, cand, chain, Dlist))

print("| Stage | " + " | ".join(f"{r[0]} (K = {r[1]:g}, {r[2]} x {r[3]} px)" for r in rows) + " |")
print("|---|" + "---:|" * len(rows))
print("| Edge bitset (one bit per working pixel) | " + " | ".join(f"{kb(r[4]):.1f} KB" for r in rows) + " |")
print("| A. XDoG lines into the bitset | " + " | ".join(f"{kb(r[5]):.1f} KB" for r in rows) + " |")
print("| B. Thinning in place + tracing into the stroke IR | " + " | ".join(f"{kb(r[6]):.1f} KB" for r in rows) + " |")
print("| C. Tone hatching, streamed (per level) | " + " | ".join(f"{kb(r[7]):.1f} KB" for r in rows) + " |")
print("| D. Tiled postman route, candidates kept in a sorted list | " + " | ".join(f"{kb(r[15]):.1f} KB" for r in rows) + " |")
print("| D. Tiled postman route, candidates made when needed (chosen) | " + " | ".join(f"{kb(r[8]):.1f} KB" for r in rows) + " |")
print("| of which the ink map | " + " | ".join(f"{kb(r[9]):.1f} KB" for r in rows) + " |")
print("| **Peak (the largest stage, chosen router)** | " + " | ".join(f"**{kb(max(r[5:9])):.1f} KB**" for r in rows) + " |")
print("| Peak + 10 % (allocator, rounding) | " + " | ".join(f"{kb(max(r[5:9]) * 1.1):.0f} KB" for r in rows) + " |")
print()
print("Counts used (maxima over the 24 pictures): " + "; ".join(f"{r[0]}: tile nodes {r[10]}, odd {r[11]}, edges {r[12]}, candidates {r[13]}, longest chain {r[14]} px" for r in rows))
