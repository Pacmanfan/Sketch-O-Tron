"""Landmarks: four places drawn from general knowledge of their shape, as bold posters.

Each is a strong silhouette in a few tones (white, ruled light, hatched dark, solid black)
on a calm background that fills the sheet. Nothing here is traced or copied: every
shape is written out below.
"""
import math

from shapely.geometry import LineString, Polygon
from shapely.ops import unary_union

from .engine import Art, Hatch, H, W, arc, circle, rect, smooth

BLACK = 2.0     # hatch spacing that reads as solid black


# ---- helpers ------------------------------------------------------------------------------
def at(points, y):
    """x of a line given as (x, y) points with rising y, at height y (straight between points)."""
    if y <= points[0][1]:
        return points[0][0]
    for (x0, y0), (x1, y1) in zip(points[:-1], points[1:]):
        if y <= y1:
            return x0 + (x1 - x0) * (y - y0) / ((y1 - y0) or 1.0)
    return points[-1][0]


def rule(art, y0, y1, step, x0=0.0, x1=W, name="sky"):
    """Level lines from y0 to y1, `step` apart: a ruled sky. Lines, not hatching: each ends
    on whatever stands in the sky, and nothing joins one line to the next across a corner."""
    y = y0
    while y < y1 + 1e-6:
        art.line([(x0, y), (x1, y)], weight=1, name=name)
        y += step


def band_cloud(bars):
    """A cloud of level bars with round ends: (x, y, width, height) each, overlapping."""
    return unary_union([Polygon(rect(x, y, w, h, r=h / 2.0)) for x, y, w, h in bars])


def crowns(discs, base):
    """Tree crowns: discs (x, y, r) joined, standing on the level `base`."""
    parts = [Polygon(circle(x, y, r)) for x, y, r in discs]
    x0 = min(x - r for x, y, r in discs)
    x1 = max(x + r for x, y, r in discs)
    y0 = min(y for x, y, r in discs)
    parts.append(Polygon(rect(x0 + 4, y0, x1 - x0 - 8, base - y0)))
    return unary_union(parts)


def skyline(x, base, houses):
    """A row of roofs from x to the right: (width, height, kind) each.

    kinds: 'flat', 'mansard' (slanted sides), 'dome' (with its lantern), 'spire'."""
    pts = [(x, base)]
    for w, h, kind in houses:
        top = base - h
        if kind == "mansard":
            pts += [(x, top + 9), (x + 4, top), (x + w - 4, top), (x + w, top + 9)]
        elif kind == "dome":
            r = w / 2.0 - 3
            pts += [(x, top + r + 14), (x + 3, top + r + 14), (x + 3, top + r + 6)]
            pts += arc(x + w / 2.0, top + r + 6, r, r, 180, 268, 8)
            pts += [(x + w / 2.0 - 1.5, top - 9), (x + w / 2.0 + 1.5, top - 9)]
            pts += arc(x + w / 2.0, top + r + 6, r, r, 272, 360, 8)
            pts += [(x + w - 3, top + r + 14), (x + w, top + r + 14)]
        elif kind == "spire":
            pts += [(x, top + 26), (x + w / 2.0, top), (x + w, top + 26)]
        else:
            pts += [(x, top), (x + w, top)]
        x += w
    pts.append((x, base))
    return pts


def onion(body, step, count):
    """Lines that follow the outline of `body` inwards, `step` apart: the stripes of a wave.

    `body` reaches beyond the sheet where the wave does, so the stripes follow only its
    free edge and run out at the frame."""
    out = []
    for k in range(1, count + 1):
        inner = body.buffer(-k * step)
        for part in (inner.geoms if hasattr(inner, "geoms") else [inner]):
            if not part.is_empty and part.area > 4 * step * step:
                out.append(list(part.exterior.coords))
    return out


def ripples(curve, body, step, count):
    """Lines inside `body` that run beside `curve`, `step` apart: the stripes of a wave's face."""
    out = []
    line = LineString(curve)
    for k in range(1, count + 1):
        g = line.buffer(k * step, quad_segs=16).exterior.intersection(body)
        for part in (g.geoms if hasattr(g, "geoms") else [g]):
            if isinstance(part, LineString) and part.length > 2 * step:
                out.append(list(part.coords))
    return out


def inside(curve, depth):
    """`curve` moved to its left (seen along it, on the screen) by depth(t), t from 0 to 1 along it."""
    out = []
    n = len(curve)
    for i, (x, y) in enumerate(curve):
        ax, ay = curve[max(i - 1, 0)]
        bx, by = curve[min(i + 1, n - 1)]
        d = math.hypot(bx - ax, by - ay) or 1.0
        w = depth(i / (n - 1.0))
        out.append((x + (by - ay) / d * w, y - (bx - ax) / d * w))
    return out


# ---- Eiffel Tower -------------------------------------------------------------------------
def eiffel_tower():
    """The tower at full height in the middle of the sheet: splayed legs with the great arch,
    the platforms as black bands, the tapering shaft with its crosses, cabin and mast;
    behind it the roofs of the city and the trees of the park, before it a stone bridge
    of five arches over the river."""
    art = Art()
    cx = 260.0
    G = 300.0                   # the ground the tower stands on
    deck, water = 296.0, 332.0  # the bridge's parapet top and the river's level
    # the sky, in three bands that grow lighter towards the horizon
    rule(art, 5, 90, 5.0)
    rule(art, 97, 188, 7.0)
    rule(art, 197, 290, 9.0)
    art.shape(circle(96, 62, 31), weight=2, name="sun")
    art.shape(band_cloud([(-20, 122, 128, 15), (10, 110, 76, 15), (-20, 134, 150, 14)]), weight=2, name="cloud")
    art.shape(band_cloud([(352, 46, 124, 15), (384, 34, 70, 15), (338, 58, 96, 14)]), weight=2, name="cloud")
    art.shape(band_cloud([(410, 142, 130, 14), (440, 131, 100, 14)]), weight=2, name="cloud")
    # the city's roofs
    left = [(30, 48, "mansard"), (22, 38, "flat"), (34, 54, "mansard"), (50, 62, "dome"), (28, 46, "mansard"), (22, 38, "flat"), (18, 50, "mansard")]
    right = [(18, 38, "flat"), (30, 50, "mansard"), (16, 82, "spire"), (30, 42, "flat"), (16, 82, "spire"), (34, 54, "mansard"), (24, 38, "flat"),
             (36, 50, "mansard")]
    art.shape(skyline(-6, G + 2, left), weight=2, fill=Hatch(4.0, 90), name="roofs")
    art.shape(skyline(322, G + 2, right), weight=2, fill=Hatch(4.0, 90), name="roofs")
    # the trees of the park
    art.shape(crowns([(4, 290, 12), (24, 288, 13), (46, 291, 11), (66, 288, 13), (88, 291, 12), (110, 288, 13), (132, 291, 11), (152, 288, 13),
                      (174, 290, 12), (192, 291, 11)], G + 2), weight=2, fill=Hatch(BLACK, 45), name="trees")
    art.shape(crowns([(328, 291, 11), (346, 290, 12), (368, 288, 13), (388, 291, 11), (410, 288, 13), (432, 291, 12), (454, 288, 13), (474, 291, 11),
                      (496, 288, 13), (516, 290, 12)], G + 2), weight=2, fill=Hatch(BLACK, -45), name="trees")
    # the tower: its outline from the third platform down to the feet
    side = smooth([(6, 59), (7.5, 88), (9.5, 118), (12, 148), (15, 174), (18.5, 197), (22.5, 217), (27.5, 234), (33.5, 250), (43, 272), (58, G + 2)])
    hw = lambda y: at(side, y)
    body = Polygon([(cx + x, y) for x, y in side] + [(cx - x, y) for x, y in reversed(side)])
    arch_rx, arch_ry = 34.0, 44.0
    arch = Polygon(arc(cx, G + 2, arch_rx, arch_ry, 180, 360, 40))
    gap = Polygon(smooth([(cx - 13, 245), (cx - 10, 230), (cx, 213), (cx + 10, 230), (cx + 13, 245)]))
    art.shape(body.difference(arch).difference(gap), weight=4, name="tower")
    inner = lambda y: arch_rx * math.sqrt(max(0.0, 1.0 - ((G + 2 - y) / arch_ry) ** 2))     # the arch's half width
    # the shaft: black at its thin top, then bars and crosses
    top = 92.0
    art.shape([(cx - hw(59), 59), (cx + hw(59), 59), (cx + hw(top), top), (cx - hw(top), top)], weight=1, fill=Hatch(BLACK, 90), name="shaft top")
    ys = [top, 111, 134, 161, 193]
    for y0, y1 in zip(ys[:-1], ys[1:]):
        a, b = hw(y0), hw(y1)
        if y0 > top:
            art.line([(cx - a, y0), (cx + a, y0)], weight=2, name="bar")
        art.line([(cx - a, y0), (cx + b, y1)], weight=2, name="brace")
        art.line([(cx + a, y0), (cx - b, y1)], weight=2, name="brace")
    # between the platforms: two legs, a brace in each
    for s in (-1, 1):
        y0, y1 = 212.0, 243.0
        art.line([(cx + s * 1.5, y0), (cx + s * hw(y1), y1)], weight=2, name="brace")
    art.line([(cx - hw(211), 211), (cx + hw(211), 211)], weight=1, name="bar")
    # the legs under the first platform: a zigzag of braces down each
    for s in (-1, 1):
        zig = [(cx + s * 12.0, 253.0)]
        for k, y in enumerate((267.0, 281.0, deck)):
            zig.append((cx + s * (hw(y) if k % 2 == 0 else inner(y)), y))
        art.line(zig, weight=2, name="brace")
    # platforms, cabin and mast
    art.shape(rect(cx - hw(248) - 4, 243, 2 * hw(248) + 8, 10), weight=1, fill=Hatch(BLACK, 0), name="first platform")
    art.shape(rect(cx - hw(197) - 3.5, 193, 2 * hw(197) + 7, 8), weight=1, fill=Hatch(BLACK, 0), name="second platform")
    art.shape(rect(cx - 10, 53, 20, 6), weight=1, fill=Hatch(BLACK, 0), name="third platform")
    art.shape([(cx - 6.5, 53), (cx - 6.5, 44), (cx - 3, 37), (cx + 3, 37), (cx + 6.5, 44), (cx + 6.5, 53)], weight=1, fill=Hatch(BLACK, 0), name="cabin")
    art.line([(cx, 37), (cx, 8)], weight=2, name="mast")
    # the bridge before it, and the river
    art.shape(rect(0, deck, W, water - deck), weight=2, name="bridge")
    art.shape(rect(0, deck, W, 7), weight=2, name="parapet")
    for k in range(5):
        art.shape(arc(51.9 + 103.8 * k, water, 43, 24, 180, 360, 40), weight=2, fill=Hatch(BLACK, 0), name="arch")
    art.shape(rect(0, water, W, H - water), weight=2, fill=Hatch(4.6, 0, kind="scallop", amp=-2.5, length=14, shift=0.5, phase=0.4), name="river")
    return art.build()


# ---- Big Ben ------------------------------------------------------------------------------
def big_ben():
    """The clock tower right of the middle, at full height: the panelled shaft, the great
    dial at three o'clock, belfry, pinnacles and the stepped spire; the long palace with
    its buttresses and towers to the left, the bridge to the right, the Thames below."""
    art = Art()
    tx = 350.0
    bank, water = 292.0, 300.0      # the top of the river wall and the river's level
    rule(art, 5, 60, 5.0)
    rule(art, 67, 288, 7.0)
    art.shape(band_cloud([(60, 38, 150, 16), (92, 25, 86, 16), (40, 51, 120, 15)]), weight=2, name="cloud")
    art.shape(band_cloud([(196, 96, 104, 14), (222, 85, 60, 14)]), weight=2, name="cloud")
    art.shape(band_cloud([(420, 66, 130, 16), (446, 53, 80, 16), (404, 79, 100, 15)]), weight=2, name="cloud")
    art.shape(band_cloud([(436, 176, 110, 14), (410, 188, 90, 13)]), weight=2, name="cloud")
    # the palace: roof, front with two rows of windows, buttresses with pinnacles
    art.shape(rect(-2, 224, 327, 18), weight=2, fill=Hatch(BLACK, 0), name="palace roof")
    art.shape(rect(-2, 240, 327, bank - 240), weight=2, fill=Hatch(4.5, 90), name="palace")
    art.shape(rect(-2, 262, 327, 6), weight=1, name="string course")
    for n in range(9):
        x = 86.0 + 27.0 * n
        art.shape([(x - 3.5, bank), (x - 3.5, 230), (x, 214), (x + 3.5, 230), (x + 3.5, bank)], weight=1, name="buttress")
    # the central tower
    art.shape(rect(166, 204, 26, 26), weight=2, fill=Hatch(4.0, 90), name="central tower")
    art.shape([(163, 204), (179, 150), (195, 204)], weight=2, fill=Hatch(BLACK, 0), name="central spire")
    art.line([(179, 150), (179, 138)], weight=2, name="finial")
    # the Victoria Tower at the far end
    art.shape(rect(14, 150, 56, bank - 150), weight=2, fill=Hatch(4.5, 90), name="Victoria Tower")
    for y in (184, 218, 252):
        art.shape(rect(14, y, 56, 6), weight=1, name="string course")
    for x in (10, 61):
        art.shape([(x, bank), (x, 138), (x + 4.5, 122), (x + 9, 138), (x + 9, bank)], weight=2, name="turret")
    art.line([(42, 150), (42, 104)], weight=2, name="flagpole")
    art.shape(rect(42, 104, 20, 12), weight=1, fill=Hatch(BLACK, 0), name="flag")
    # the clock tower: shaft with three tiers of panels
    k = 0.92                        # the tower's widths, all at once
    art.shape(rect(tx - 27 * k, 174, 54 * k, bank - 174 + 4), weight=3, name="shaft")
    for y0, y1 in ((187, 219), (219, 253), (253, 288)):
        art.shape(rect(tx - 20 * k, y0, 40 * k, y1 - y0), weight=1, fill=Hatch(3.0, 90), name="panels")
    for y in (219, 253):
        art.line([(tx - 27 * k, y), (tx + 27 * k, y)], weight=2, name="string course")
    art.shape([(tx - 27 * k, 180), (tx - 34 * k, 171), (tx + 34 * k, 171), (tx + 27 * k, 180)], weight=2, name="corbel")
    # the clock stage and its dial
    cy, R = 142.0, 24.0 * k
    art.shape(rect(tx - 32 * k, 112, 64 * k, 60), weight=3, fill=Hatch(BLACK, 90), name="clock stage")
    art.shape(circle(tx, cy, R), weight=3, name="dial")
    for n in range(12):
        a = math.radians(30.0 * n)
        art.line([(tx + 0.7 * R * math.sin(a), cy - 0.7 * R * math.cos(a)), (tx + R * math.sin(a), cy - R * math.cos(a))],
                 weight=2 if n % 3 == 0 else 1, name="hour mark")
    art.line([(tx, cy), (tx, cy - 0.7 * R)], weight=2, name="minute hand")
    art.line([(tx, cy), (tx + 0.46 * R, cy)], weight=3, name="hour hand")
    # cornice, belfry, pinnacles
    art.shape(rect(tx - 36 * k, 105, 72 * k, 8), weight=2, name="cornice")
    art.shape(rect(tx - 26 * k, 89, 52 * k, 16), weight=2, fill=Hatch(4.5, 90), name="belfry")
    for s in (-1, 1):
        x = tx + s * 31.5 * k
        art.shape([(x - 4.5, 105), (x - 4.5, 95), (x, 81), (x + 4.5, 95), (x + 4.5, 105)], weight=2, name="pinnacle")
    # the spire in two steps, with the lantern between
    art.shape([(tx - 28 * k, 89), (tx - 15 * k, 58), (tx + 15 * k, 58), (tx + 28 * k, 89)], weight=2, fill=Hatch(BLACK, 0), name="roof")
    art.shape(rect(tx - 15 * k, 47, 30 * k, 11), weight=2, name="lantern")
    art.shape([(tx - 18 * k, 47), (tx, 18), (tx + 18 * k, 47)], weight=2, fill=Hatch(BLACK, 0), name="spire")
    art.line([(tx, 18), (tx, 7)], weight=2, name="finial")
    # the river wall, the bridge with its lamps, the river and a boat
    art.shape(rect(-2, bank, 384, water - bank), weight=2, name="river wall")
    art.shape(rect(tx + 27 * k, 270, 180, water - 270), weight=2, name="bridge")
    art.shape(rect(tx + 27 * k, 270, 180, 7), weight=2, name="parapet")
    for c in (420.0, 488.0):
        art.shape(arc(c, water, 28, 19, 180, 360, 30), weight=2, fill=Hatch(BLACK, 0), name="arch")
    for x in (390.0, 454.0, 518.0):
        art.line([(x, 270), (x, 250)], weight=2, name="lamp post")
        art.shape(circle(x, 245, 5), weight=2, name="lamp")
    art.shape(rect(0, water, W, H - water), weight=2, fill=Hatch(6.0, 0, kind="scallop", amp=-3.0, length=16, shift=0.5, phase=4.8), name="river")
    # the tower's reflection: a dark column with ragged sides
    left, right = [], []
    for n in range(8):
        y = water + 3 + 6.0 * n
        left.append((tx - 22 + (3 if n % 2 else -3), y))
        right.append((tx + 22 + (-3 if n % 2 else 3), y))
    art.shape(left + right[::-1], weight=1, fill=Hatch(3.0, 0, phase=1.5), name="reflection")
    art.shape([(70, 318), (176, 318), (164, 332), (80, 332)], weight=2, fill=Hatch(BLACK, 0), name="boat")
    art.shape(rect(96, 307, 52, 11), weight=2, name="boat cabin")
    art.shape(rect(114, 295, 10, 12), weight=1, fill=Hatch(BLACK, 0), name="funnel")
    return art.build()


# ---- Golden Gate Bridge -------------------------------------------------------------------
def golden_gate_bridge():
    """The bridge across the whole sheet: two towers of two legs with their portal struts,
    the cables from shore to shore, the suspender ropes and the level deck with its truss;
    headlands at both ends, the sun between the towers, a steamer and a sailing boat below.

    Seen square from the side, where the two cables lie one behind the other: they are
    one bold line. What hangs under it (ropes on white) is kept clear of the ruled sky."""
    art = Art()
    deck, truss = 206.0, 10.0       # the deck's top and the depth of its truss
    top, foot = 46.0, 252.0         # the towers' tops and the tops of their piers
    sea = 242.0
    towers = (134.0, 386.0)
    gap = 13.0                      # from a tower's middle to the middle of a leg
    xm, half = (towers[0] + towers[1]) / 2.0, (towers[1] - towers[0]) / 2.0
    low = 194.0                     # the cable's lowest point
    rule(art, 5, 40, 5.0)
    rule(art, 47, 236, 7.0)
    art.shape(circle(260, 96, 34), weight=2, name="sun")
    art.shape(band_cloud([(10, 22, 96, 14), (34, 11, 50, 14), (28, 33, 60, 13)]), weight=2, name="cloud")
    art.shape(band_cloud([(420, 100, 130, 15), (450, 88, 100, 15), (440, 112, 110, 14)]), weight=2, name="cloud")
    # the far shore, and the sea, darker towards the viewer
    art.shape(smooth([(-4, 236), (60, 230), (130, 235), (200, 229), (260, 234), (330, 228), (400, 234), (470, 229), (523, 235)]) + [(523, 246), (-4, 246)],
              weight=1, fill=Hatch(4.0, 90), name="far shore")
    # (the two seas meet between two rows of waves, so that no row is cut along its length)
    art.shape(rect(0, sea, W, 54.5), weight=2, fill=Hatch(6.0, 0, kind="scallop", amp=-3.0, length=16, shift=0.5, phase=1.5), name="sea")
    art.shape(rect(0, sea + 54.5, W, H - sea - 54.5), weight=0, fill=Hatch(4.5, 0, kind="scallop", amp=-3.0, length=16, shift=0.5, phase=4.0), name="near sea")
    # the cables: a parabola between the towers, a slack line from each tower to its shore
    cable_y = lambda x: low - (low - top) * ((x - xm) / half) ** 2
    main = [(xm + half * u / 40.0, cable_y(xm + half * u / 40.0)) for u in range(-40, 41)]

    def side(x0, x1):
        return [(x0 + (x1 - x0) * t / 20.0, top + (deck - top) * t / 20.0 + 36.0 * (t / 20.0) * (1 - t / 20.0)) for t in range(21)]

    left, right = side(towers[0], towers[0] - 158), side(towers[1], towers[1] + 158)
    # what hangs under the cables stands on white, clear of sky and hills
    art.shape(main + [(towers[1], deck), (towers[0], deck)], weight=0, name="main span")
    art.shape(left + [(towers[0], deck)], weight=0, name="side span")
    art.shape(right + [(towers[1], deck)], weight=0, name="side span")
    # the deck: two chords and the truss between them
    art.shape(rect(-4, deck, W + 8, truss), weight=2, name="deck")
    zig = []
    k = -30
    while xm + 9.0 * k < W + 9:
        zig.append((xm + 9.0 * k, deck + (truss if k % 2 else 0.0)))
        k += 1
    art.line(zig, weight=1, name="truss")
    art.line(main, weight=3, name="cable")
    art.line(left, weight=3, name="cable")
    art.line(right, weight=3, name="cable")
    # the ropes
    for k in range(-40, 41):
        x = xm + 9.0 * k
        if not 0 < x < W or min(abs(x - towers[0]), abs(x - towers[1])) < 24:
            continue
        if towers[0] < x < towers[1]:
            y = cable_y(x)
        else:
            pts = sorted(left if x < xm else right)
            y = next(y0 + (y1 - y0) * (x - x0) / (x1 - x0) for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]) if x0 <= x <= x1)
        if deck - y > 7:
            art.line([(x, y - 1), (x, deck)], weight=1, name="rope")
    # the headlands the bridge lands on: before its ends, behind its towers
    art.shape(smooth([(0, 100), (22, 104), (44, 128), (60, 164), (74, 198), (92, 224), (120, 238), (150, 243)]) + [(150, 248), (0, 248)],
              weight=2, fill=Hatch(3.0, 40), name="headland")
    art.shape(smooth([(519, 146), (500, 150), (484, 170), (472, 198), (462, 224), (452, 242)]) + [(452, 248), (519, 248)],
              weight=2, fill=Hatch(3.0, -40), name="headland")
    # the towers: struts between the legs, a brace under the deck, the stepped legs, the pier
    def leg(x):
        steps = ((top + 6, 4.0), (92.0, 5.0), (130.0, 6.0), (168.0, 7.0))     # where it grows wider, and its half width from there
        edge = []
        for k, (y, w) in enumerate(steps):
            y1 = steps[k + 1][0] if k + 1 < len(steps) else foot
            edge += [(x + w, y), (x + w, y1)]
        return edge + [(2 * x - px, py) for px, py in reversed(edge)]

    for xc in towers:
        under = deck + truss
        for y0, y1 in ((56, 68), (92, 102), (130, 140), (168, 178), (under + 3, under + 10)):
            art.shape(rect(xc - gap, y0, 2 * gap, y1 - y0), weight=1, fill=Hatch(BLACK, 0), name="strut")
        art.line([(xc - gap, under + 10), (xc + gap, foot)], weight=2, name="brace")
        art.line([(xc + gap, under + 10), (xc - gap, foot)], weight=2, name="brace")
        for s in (-1, 1):
            art.shape(leg(xc + s * gap), weight=1, fill=Hatch(BLACK, 90), name="leg")
        art.shape(rect(xc - gap - 6, top, 2 * gap + 12, 7), weight=1, fill=Hatch(BLACK, 0), name="tower top")
        art.shape(rect(xc - 27, foot, 54, 13), weight=2, name="pier")
    # a steamer far out, and a sailing boat
    art.shape([(266, 262), (340, 262), (332, 273), (274, 273)], weight=2, fill=Hatch(BLACK, 0), name="steamer")
    art.shape(rect(288, 253, 34, 9), weight=2, name="steamer deckhouse")
    art.shape(rect(300, 242, 9, 11), weight=1, fill=Hatch(BLACK, 90), name="steamer funnel")
    bx = 204.0
    art.shape([(bx - 38, 306), (bx + 38, 306), (bx + 26, 320), (bx - 28, 320)], weight=2, fill=Hatch(BLACK, 0), name="hull")
    art.line([(bx, 306), (bx, 254)], weight=2, name="mast")
    art.shape([(bx + 4, 259), (bx + 4, 301), (bx + 36, 301)], weight=2, name="sail")
    art.shape([(bx - 4, 268), (bx - 4, 301), (bx - 30, 301)], weight=2, fill=Hatch(3.5, 90), name="jib")
    return art.build()


# ---- Mount Fuji ---------------------------------------------------------------------------
def mount_fuji():
    """The mountain alone above a band of mist: the broad cone, its flat top and the snow
    running down in tongues over dark slopes; before it the sea, with a great wave rising
    at the right and curling towards the mountain, a boat and two swells. A composition of
    this project's own: the mountain is the subject and the wave its frame."""
    art = Art()
    rule(art, 5, 90, 5.0)
    rule(art, 97, 236, 7.0)
    art.shape(circle(84, 70, 38), weight=2, name="sun")
    art.shape(band_cloud([(352, 44, 150, 14), (380, 32, 86, 14), (338, 56, 104, 13)]), weight=2, name="cloud")
    # the mountain: two flanks that meet in a ridge, the left one in the light
    lslope = smooth([(-30, 208), (10, 194), (60, 172), (104, 144), (140, 114), (172, 84), (199, 54)])
    summit = [(206, 50), (214, 53), (223, 49), (231, 54)]
    rslope = smooth([(231, 54), (261, 84), (295, 114), (337, 146), (389, 178), (453, 206), (540, 232)])
    mountain = Polygon(lslope + summit + rslope + [(540, 260), (-30, 260)])
    ridge = smooth([(218, 51), (222, 100), (232, 150), (250, 200), (276, 262)])
    lit = Polygon([(-60, -20), (218, -20)] + ridge + [(276, 300), (-60, 300)])
    art.shape(mountain.intersection(lit), weight=2, fill=Hatch(3.2, -36), name="left flank")
    art.shape(mountain.difference(lit), weight=2, fill=Hatch(2.3, 36), name="right flank")
    # the snow: from the top down in tongues
    edge = [(140, 108), (158, 126), (170, 104), (184, 138), (196, 108), (208, 148), (220, 112), (232, 144), (244, 108), (258, 134), (270, 104),
            (284, 124), (300, 108)]
    snow = mountain.intersection(Polygon([(-20, -20), (540, -20), (540, 108)] + edge[::-1] + [(-20, 108)]))
    art.shape(snow, weight=2, name="snow")
    # the sea, and a boat on it
    art.shape(rect(0, 240, W, H - 240), weight=2, fill=Hatch(5.5, 0, kind="scallop", amp=-3.0, length=16, shift=0.5, phase=3.0), name="sea")
    art.shape([(88, 276), (150, 276), (140, 287), (98, 287)], weight=2, fill=Hatch(BLACK, 0), name="boat")
    art.line([(120, 276), (120, 250)], weight=2, name="mast")
    art.shape(rect(106, 252, 28, 19), weight=2, fill=Hatch(5.0, 90), name="sail")
    # a swell behind the wave's foot
    far = Polygon(smooth([(150, 344), (186, 312), (226, 296), (268, 292), (306, 300), (336, 318), (356, 350)]) + [(356, 460), (150, 460)])
    art.shape(far, weight=2, name="swell")
    for ring in onion(far, 4.5, 8):
        art.line(ring, weight=1, name="swell stripe")
    # mist about the mountain's foot, down to the sea
    art.shape(band_cloud([(-30, 190, 150, 16), (-30, 204, 250, 17), (-30, 219, 320, 24)]), weight=2, name="mist")
    art.line([(0, 206), (112, 206)], weight=1, name="mist streak")
    art.line([(0, 222), (206, 222)], weight=1, name="mist streak")
    art.shape(band_cloud([(300, 184, 240, 16), (250, 198, 300, 17), (270, 212, 280, 18), (236, 226, 320, 18)]), weight=2, name="mist")
    # the great wave: its back and lip, and the hollow under the lip
    lip = smooth([(860, 440), (660, 310), (560, 240), (506, 204), (470, 180), (438, 160), (408, 148), (378, 144), (352, 150), (332, 164), (319, 182),
                  (313, 200), (314, 217)])
    hollow = smooth([(314, 217), (322, 204), (336, 196), (352, 194), (370, 200), (382, 214), (388, 236), (386, 260), (376, 280), (358, 298),
                     (332, 312), (300, 320), (266, 326), (240, 334), (222, 350), (206, 390), (196, 440)])
    body = Polygon(lip + hollow[1:] + [(196, 520), (860, 520)])
    art.shape(body, weight=3, name="wave")
    for stripe in ripples(hollow, body, 4.0, 75):
        art.line(stripe, weight=1, name="wave stripe")
    face = hollow[:-16]
    shade = Polygon(face + inside(face, lambda t: 14.0 * math.sin(math.pi * min(1.0, t * 1.02)) ** 0.6)[::-1])
    art.shape(shade.intersection(body), weight=2, fill=Hatch(BLACK, 0), name="wave shadow")
    # foam on the lip: round fingers along the crest, and a curl of them under its tip
    crest = LineString([q for q in lip if q[0] < 452])
    foam = [crest.buffer(6.0), body.intersection(Polygon(circle(314, 210, 16)))]
    d = 0.0
    while d < crest.length - 12:
        q = crest.interpolate(d)
        foam.append(Polygon(circle(q.x, q.y - 2.0, 9.5)))
        d += 15.0
    for x, y, r in ((306, 222, 8.5), (318, 229, 8.0), (330, 224, 7.0), (337, 214, 6.0)):
        foam.append(Polygon(circle(x, y, r)))
    art.shape(unary_union(foam), weight=2, name="foam")
    # a swell in the left foreground
    swell = Polygon(smooth([(-40, 330), (10, 306), (70, 296), (130, 300), (180, 314), (222, 338), (250, 380)]) + [(250, 460), (-40, 460)])
    art.shape(swell, weight=3, name="swell")
    for ring in onion(swell, 4.5, 9):
        art.line(ring, weight=1, name="swell stripe")
    return art.build()


PICTURES = [
    ("eiffel-tower", "Eiffel Tower", "The tower over the roofs of Paris and a bridge on the Seine.", eiffel_tower),
    ("big-ben", "Big Ben", "The clock tower, the palace and the Thames at three o'clock.", big_ben),
    ("golden-gate-bridge", "Golden Gate Bridge", "The bridge from shore to shore, the sun between its towers.", golden_gate_bridge),
    ("mount-fuji", "Mount Fuji", "The snow-capped mountain over the mist, and a great wave.", mount_fuji),
]
