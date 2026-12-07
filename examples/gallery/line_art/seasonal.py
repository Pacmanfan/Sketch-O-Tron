"""Seasonal: four gift pictures, bold and symmetric like a greeting card or a woodcut.

Each is a few flat tones (black, dark, mid, white) inside bold outlines, composed back
to front like paper cut-outs, with a patterned background that ties every part to the
frame by ink. All of it is this project's own drawing: every shape is written here.
"""
import math

from shapely import affinity
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

from .engine import Art, Contour, Hatch, H, W, arc, bezier, circle, ellipse, mirror, move, rect, smooth, spiral


# ---- helpers ------------------------------------------------------------------------
def _bar(x0, x1, half, tip=None):
    """A bar along +x from x0 to x1, `half` wide to each side, pointed at x1."""
    tip = half * 1.5 if tip is None else tip
    return Polygon([(x0, -half), (x1 - tip, -half), (x1, 0.0), (x1 - tip, half), (x0, half)])


def _ngon(r, n=6, turn=0.0):
    return Polygon([(r * math.cos(math.radians(turn + 360.0 * k / n)), r * math.sin(math.radians(turn + 360.0 * k / n))) for k in range(n)])


def _six(arm, turn=30.0):
    """One arm (along +x from the origin) six times, 60 degrees apart."""
    return unary_union([affinity.rotate(arm, turn + 60.0 * k, origin=(0, 0)) for k in range(6)])


def _branched(R, stem, branches, hub=0.0, hole=0.0, turn=30.0):
    """A six-armed crystal: arms of length R and half width `stem`, with pairs of side
    branches (distance along the arm, length, half width) at 60 degrees, a hexagonal
    hub and a hexagonal hole in it."""
    arm = _bar(0.0, R, stem)
    for d, l, hw in branches:
        for sgn in (1, -1):
            b = affinity.translate(affinity.rotate(_bar(0.0, l, hw), sgn * 60.0, origin=(0, 0)), d, 0.0)
            arm = arm.union(b)
    flake = _six(arm, turn)
    if hub > 0:
        flake = flake.union(_ngon(hub, 6, turn))
    if hole > 0:
        flake = flake.difference(_ngon(hole, 6, turn))
    return flake


def _at(geom, x, y, s=1.0, turn=0.0):
    g = geom
    if turn:
        g = affinity.rotate(g, turn, origin=(0, 0))
    if s != 1.0:
        g = affinity.scale(g, s, s, origin=(0, 0))
    return affinity.translate(g, x, y)


# ---- snowflake ----------------------------------------------------------------------
def snowflake():
    """A large six-armed crystal, white on a night sky ruled dark, with four smaller
    flakes of other kinds beside it, falling snow and drifts along the bottom."""
    art = Art()
    art.shape(rect(0, 0, W, H), weight=0, fill=Hatch(3.0, 0), name="sky")

    cx, cy, R = W / 2, 162.0, 150.0
    hole = 12.0
    big = _at(_branched(R, 10.0, [(52.0, 28.0, 7.0), (86.0, 46.0, 7.0), (119.0, 27.0, 6.5)], hub=36.0, hole=hole), cx, cy)

    # the smaller flakes: a forked star, a star with drops, a plate with points, a star of twelve rays
    forked = _branched(48.0, 5.0, [(28.0, 19.0, 4.5)], hub=12.0)
    drop = _bar(0.0, 32.0, 4.5, 0.0).union(Point(35.0, 0.0).buffer(9.5, 12))
    drops = _six(drop, 30.0).union(Point(0, 0).buffer(12.0, 16))
    plate = _six(_bar(0.0, 48.0, 6.0), 30.0).union(_ngon(29.0, 6, 0.0)).difference(_ngon(11.0, 6, 0.0))
    rays = _six(_bar(0.0, 48.0, 5.0), 30.0).union(_six(_bar(0.0, 27.0, 4.5), 0.0)).union(Point(0, 0).buffer(13.0, 16))
    px, py = 458.0, 80.0
    small = [(_at(forked, 61, 74), "forked flake"), (_at(drops, 63, 206), "drop flake"),
             (_at(plate, px, py), "plate flake"), (_at(rays, 457, 212), "ray flake")]

    # drifts of snow along the bottom: one in shadow behind at each side, one white in front
    left = smooth([(-2, 282), (40, 276), (95, 288), (150, 310), (196, 334), (210, 352)]) + [(-2, 352)]
    front = smooth([(-2, 322), (55, 306), (120, 310), (190, 324), (cx, 331), (329, 324), (399, 310), (464, 306), (521, 322)]) + [(521, 360), (-2, 360)]
    for hump in (Polygon(left), Polygon(mirror(left, cx))):
        art.shape(hump, weight=2, name="drift behind")
        for k in range(12):         # its shadow: level lines of their own, each from edge to edge of the drift
            cut = LineString([(-5.0, 284.0 + 6.0 * k), (W + 5.0, 284.0 + 6.0 * k)]).intersection(hump.intersection(box(0, 0, W, H)))
            for g in getattr(cut, "geoms", [cut]):
                if g.geom_type == "LineString" and g.length > 4.0:
                    art.line(list(g.coords), weight=1, name="drift shadow")
    art.shape(front, weight=2, name="drift")

    # falling snow: white dots where there is room (well clear of everything: a row of
    # the sky's ruling shorter than a dozen units between two shapes would be linked askew)
    taken = unary_union([big] + [g for g, _ in small] + [Polygon(left), Polygon(mirror(left, cx)), Polygon(front), box(0, 0, W, H).boundary.buffer(8.0)])
    dots = []
    n = 0
    for j in range(15):
        for i in range(24):
            x = 14.0 + i * 21.5 + (10.7 if j % 2 else 0.0) + 5.0 * math.sin(1.7 * i + 2.3 * j)
            y = 16.0 + j * 21.0 + 5.0 * math.cos(2.1 * i + 1.3 * j)
            n += 1
            r = (4.0, 5.2, 4.6)[n % 3]
            p = Point(x, y)
            if p.distance(taken) > r + 14.5 and all(math.hypot(x - a, y - b) > 36.0 for a, b, _ in dots):
                dots.append((x, y, r))
    for x, y, r in dots:
        art.shape(circle(x, y, r, 12), weight=1, name="snow")

    for g, name in small:
        art.shape(g, weight=2, name=name)
    for k in range(6):          # the plate's hole hangs on short spokes to the plate's corners
        a = math.radians(60 * k)
        art.line([(px + 11 * math.cos(a), py + 11 * math.sin(a)), (px + 29 * math.cos(a), py + 29 * math.sin(a))], weight=1, name="plate spoke")
    art.shape(big, weight=3, name="crystal")
    for k in range(6):          # and the crystal's on the veins of its arms
        a = math.radians(30 + 60 * k)
        art.line([(cx + hole * math.cos(a), cy + hole * math.sin(a)), (cx + R * math.cos(a), cy + R * math.sin(a))], weight=1, name="vein")
    return art.build()


# ---- Christmas tree -----------------------------------------------------------------
def _star(cx, cy, r, inner=0.42, points=5, turn=-90.0):
    out = []
    for k in range(2 * points):
        rr = r if k % 2 == 0 else r * inner
        a = math.radians(turn + 180.0 * k / points)
        out.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    return out


def _bow(art, x, y, s=1.0, fill=None):
    """A ribbon bow with its knot at x, y: two loops and a knot."""
    loop = smooth([(0, 0), (-9, -11), (-19, -12), (-21, -3), (-12, 2)], closed=True)
    for side in (1, -1):
        art.shape([(x + side * a * s, y + b * s) for a, b in loop], weight=2, fill=fill, name="bow")
    art.shape(circle(x, y, 4.0 * s, 10), weight=2, name="knot")


def _present(art, x, y, w, h, fill, ribbon=None, band=8.0, across=True, bow=None, name="present"):
    """A wrapped box standing on y + h, with a ribbon up its middle (and across it) and a bow."""
    art.shape(rect(x, y, w, h), weight=2, fill=fill, name=name)
    if across:
        art.shape(rect(x, y + h * 0.5 - band / 2, w, band), weight=1, fill=ribbon, name="ribbon")
    art.shape(rect(x + w / 2 - band / 2, y, band, h), weight=1, fill=ribbon, name="ribbon")
    _bow(art, x + w / 2, y - 3.0, 1.0, bow)


def christmas_tree():
    """A tree of four tiers, dark, hung with white baubles and zigzag garlands under a
    star, in a room: a window with falling snow, a wreath, a brick fireplace with
    stockings, and wrapped presents on the floor."""
    art = Art()
    floor = 298.0
    # The wallpaper's stripes and the floorboards are single lines from edge to edge
    # (what stands in front of them cuts them where its outline is), not a hatching:
    # every one ends on an outline and none is linked to the next across the paper.
    hung = {172.0: 74.0, 204.0: 40.0, 308.0: 40.0, 340.0: 74.0}      # stars hanging on four of the stripes: x -> y
    for k in range(65):
        x = 4.0 + 8.0 * k
        if x in hung:
            art.line([(x, 0.0), (x, hung[x])], weight=2, name="string")
            art.line([(x, hung[x]), (x, floor)], weight=1, name="wallpaper")
        else:
            art.line([(x, 0.0), (x, floor)], weight=1, name="wallpaper")
    for x, y in hung.items():
        art.shape(_star(x, y, 13.5, 0.45), weight=1, fill=Hatch(2.0, 90), name="hanging star")
    art.line([(0.0, floor), (W, floor)], weight=2, name="skirting")
    for k in range(1, 7):
        art.line([(0.0, floor + 7.0 * k), (W, floor + 7.0 * k)], weight=1, name="floorboard")

    # the window: four black panes with falling snow
    wx, wy, ww, wh, bar = 24.0, 30.0, 120.0, 140.0, 8.0
    art.shape(rect(wx, wy, ww, wh), weight=3, name="window")
    pw, ph = (ww - 3 * bar) / 2, (wh - 3 * bar) / 2
    flakes = [(0.30, 0.22), (0.70, 0.40), (0.28, 0.64), (0.66, 0.82)]
    for i in range(2):
        for j in range(2):
            x0, y0 = wx + bar + i * (pw + bar), wy + bar + j * (ph + bar)
            art.shape(rect(x0, y0, pw, ph), weight=1, name="pane")
            rows = int(ph / 2.4)
            for k in range(rows):       # ruled black with lines of their own: the snow cuts them cleanly
                y = y0 + (ph - 2.4 * (rows - 1)) / 2 + 2.4 * k
                art.line([(x0, y), (x0 + pw, y)], weight=1, name="night")
            for n, (u, v) in enumerate(flakes):
                u2 = u if (i + j) % 2 == 0 else 1.0 - u
                art.shape(circle(x0 + u2 * pw, y0 + v * ph, 3.8 + 0.8 * ((n + i) % 2), 10), weight=1, name="snow in the window")
    cross = box(wx + bar + pw, wy, wx + 2 * bar + pw, wy + wh).union(box(wx, wy + bar + ph, wx + ww, wy + 2 * bar + ph))
    art.shape(cross, weight=1, name="glazing bars")           # they reach the frame: the panes hang on them
    art.shape(rect(wx - 8, wy + wh, ww + 16, 10.0), weight=2, name="sill")

    # the fireplace: bricks, a black hearth with a fire, a mantel with three stockings
    fx0, fx1, fy = 384.0, 504.0, 172.0
    fcx = (fx0 + fx1) / 2
    art.shape(rect(fx0, fy, fx1 - fx0, floor - fy), weight=2, name="fireplace")
    course, brick = 9.0, 20.0
    rows = int((floor - fy) / course)
    for k in range(rows):
        y = fy + course * k
        if k:
            art.line([(fx0, y), (fx1, y)], weight=1, name="course")
        x = fx0 + (brick / 2 if k % 2 else brick)
        while x < fx1 - 3.0:
            art.line([(x, y), (x, min(y + course, floor))], weight=1, name="brick joint")
            x += brick
    hearth = [(fcx - 34, floor)] + arc(fcx, 250.0, 34.0, 28.0, 180, 360) + [(fcx + 34, floor)]
    art.shape(hearth, weight=3, fill=Hatch(2.2, 0), name="hearth")
    flame = smooth([(fcx - 18, floor - 4), (fcx - 23, floor - 22), (fcx - 13, floor - 38), (fcx - 11, floor - 25), (fcx - 2, floor - 56), (fcx + 6, floor - 31),
                    (fcx + 13, floor - 44), (fcx + 22, floor - 20), (fcx + 17, floor - 4)], closed=False)
    art.shape(flame + [(fcx + 17, floor - 4), (fcx - 18, floor - 4)], weight=1, name="fire")
    art.shape(rect(fx0 - 8, fy - 13, fx1 - fx0 + 16, 13.0), weight=2, name="mantel")
    sock = [(-7, 0), (7, 0), (7, 22), (9, 26)] + arc(11, 33, 9, 7, -60, 90, 6) + [(0, 40)] + arc(-1, 33, 7, 7, 90, 180, 4) + [(-7, 26)]
    for sx in (fx0 + 18, fcx, fx1 - 20):
        art.shape(move(sock, sx, fy + 2), weight=2, fill=Hatch(2.2, 45), name="stocking")
        art.shape(rect(sx - 9.5, fy + 2, 19, 9), weight=2, name="stocking cuff")

    # the wreath above the mantel
    qx, qy = fcx, 80.0
    outer = [(qx + (40.0 + 2.5 * math.cos(math.radians(14 * a))) * math.cos(math.radians(a)), qy + (40.0 + 2.5 * math.cos(math.radians(14 * a))) * math.sin(math.radians(a))) for a in range(0, 360, 3)]
    art.shape(Polygon(outer, [circle(qx, qy, 21.0, 28)[::-1]]), weight=2, fill=Hatch(2.6, 45), name="wreath")
    for a in (-150, -90, -30, 30, 150):
        art.shape(circle(qx + 31 * math.cos(math.radians(a)), qy + 31 * math.sin(math.radians(a)), 5.0, 10), weight=1, name="berry")
    _bow(art, qx, qy + 33.0, 1.1)
    art.line([(qx, qy - 42), (qx, qy - 62)], weight=2, name="wreath ribbon")

    # the tree: four skirts, one over the other, as one silhouette
    cx = 256.0
    tiers = ((0.0, 42.0, 40.0, 98.0), (12.0, 82.0, 61.0, 156.0), (20.0, 138.0, 83.0, 214.0), (28.0, 194.0, 106.0, 272.0))
    skirts = []
    for n, (a, ya, b, yb) in enumerate(tiers):
        dx, dy = b - a, yb - ya
        half = bezier((a, ya), (a + 0.25 * dx, ya + 0.45 * dy), (a + 0.72 * dx, ya + 0.80 * dy), (b, yb), 12)
        if n < 3:           # a bough that droops from its tip, then the skirt's underside
            half += [(0.74 * b, yb + 5.0), (0.46 * b, yb - 1.0), (0.0, yb - 1.0)]
        else:               # the lowest boughs
            half += [(0.80 * b, yb + 5.0), (0.61 * b, yb - 2.0), (0.41 * b, yb + 5.0), (0.20 * b, yb - 2.0), (0.0, yb + 5.0)]
        skirts.append(Polygon([(cx - x, y) for x, y in half] + [(cx + x, y) for x, y in half[-2::-1]]))
    tree = unary_union(skirts)
    art.shape(rect(cx - 8, 262, 16, 30), weight=2, fill=Hatch(2.0, 90), name="trunk")
    art.shape([(cx - 27, 288), (cx + 27, 288), (cx + 21, 322), (cx - 21, 322)], weight=2, fill=Hatch(3.0, 0), name="pot")
    art.shape(rect(cx - 32, 282, 64, 10, 3), weight=2, name="pot rim")
    art.shape(tree, weight=3, fill=Hatch(2.2, 0), name="tree")
    for hw, y0 in ((34.0, 74.0), (56.0, 130.0), (78.0, 188.0), (102.0, 246.0)):          # garlands: zigzag bands, sagging
        n = int(hw / 7.0) + 3
        zig = [(cx + 7.0 * i, y0 + 9.0 * (1.0 - (7.0 * i / (hw + 8.0)) ** 2) + (4.5 if i % 2 else -4.5)) for i in range(-n, n + 1)]
        band = LineString(zig).buffer(3.4, join_style=2).intersection(tree.buffer(-3.0))
        for g in getattr(band, "geoms", [band]):
            if g.area > 30:
                art.shape(g, weight=1, name="garland")
    for bx, by in ((0, 109), (-21, 166), (21, 166), (-41, 224), (0, 222), (41, 224)):
        art.shape(circle(cx + bx, by, 8.0, 14), weight=2, name="bauble")
    for a, ya, b, yb in tiers[:3]:          # and one hanging from the tip of every bough above the lowest
        for side in (1, -1):
            art.shape(circle(cx + side * (b - 1.0), yb + 9.0, 7.5, 14), weight=2, name="bauble on a tip")
    art.shape(_star(cx, 28.0, 21.0), weight=3, name="star")

    # presents
    _present(art, 32, 248, 64, 72, Hatch(4.6, 0), None, 9.0, True, Hatch(2.0, 0))
    _present(art, 88, 286, 56, 44, None, Hatch(2.0, 90), 8.0, False, Hatch(2.0, 0))
    _present(art, 352, 294, 48, 40, Hatch(3.0, 45), None, 8.0, True, None)
    return art.build()


# ---- jack-o'-lantern ----------------------------------------------------------------
def _pumpkin(art, cx, cy, lobes, shades, rib=2, fill=None, chin=None, name="pumpkin"):
    """A pumpkin of overlapping lobes, the outermost pair first, the middle one (offset
    0) last: lobes = [(offset from the middle, half width, half height)]. Each side lobe
    is shaded on its outer side by `shades` curved lines that follow its edge, 6 apart;
    the middle lobe on both sides by lines that meet at its top (under the stem) and stop
    at the height `chin` (inside the mouth). Returns its silhouette."""
    parts = []
    for (d, rx, ry), count in zip(lobes, shades):
        for side in ((-1, 1) if d > 0 else (0,)):
            lx = cx + side * d
            lobe = Polygon(ellipse(lx, cy, rx, ry, 48))
            parts.append(lobe)
            art.shape(lobe, weight=rib, fill=fill, name=name + " lobe")
            for k in range(1, count + 1):
                if side:
                    curves = [[(lx + side * (rx * math.cos(math.radians(t)) - 6.0 * k), cy + ry * math.sin(math.radians(t))) for t in range(-90, 91, 5)]]
                else:
                    curves = [[(lx + e * (rx - 6.0 * k) * math.cos(math.radians(t)), cy + ry * math.sin(math.radians(t))) for t in range(-90, 91, 5)] for e in (-1, 1)]
                for c in curves:
                    cut = LineString(c).intersection(lobe if side or chin is None else lobe.intersection(box(lx - rx, cy - ry, lx + rx, chin)))
                    for g in getattr(cut, "geoms", [cut]):
                        if g.geom_type == "LineString" and g.length > 8.0:
                            art.line(list(g.coords), weight=1, name=name + " rib shading")
    return unary_union(parts)


def _bat(x, y, s):
    """A bat seen from the front, wings spread: 2 s from tip to tip."""
    half = [(0.0, -0.17), (0.08, -0.36), (0.17, -0.16)]
    half += bezier((0.17, -0.16), (0.42, -0.36), (0.74, -0.46), (1.0, -0.24), 8)[1:]
    half += bezier((1.0, -0.24), (0.88, -0.20), (0.74, -0.10), (0.70, 0.10), 5)[1:]
    half += bezier((0.70, 0.10), (0.62, -0.06), (0.48, -0.04), (0.42, 0.16), 5)[1:]
    half += bezier((0.42, 0.16), (0.36, 0.02), (0.24, 0.02), (0.17, 0.18), 5)[1:]
    half += [(0.0, 0.36)]
    pts = half + [(-a, b) for a, b in half[-2:0:-1]]
    return [(x + a * s, y + b * s) for a, b in pts]


def _spark(x, y, r):
    """A four-pointed star."""
    return [(x + (r if k % 2 == 0 else r * 0.32) * math.cos(math.radians(45 * k - 90)), y + (r if k % 2 == 0 else r * 0.32) * math.sin(math.radians(45 * k - 90))) for k in range(8)]


def _cloud(bars):
    """A cloud of level bars with round ends: [(x0, x1, y, half height)]."""
    return unary_union([LineString([(x0 + h, y), (x1 - h, y)]).buffer(h, 6) for x0, x1, y, h in bars])


def jack_o_lantern():
    """A big ribbed pumpkin with a carved face, black on its pale skin, under a full moon
    with bats, before a picket fence on a dark night, two small pumpkins beside it."""
    art = Art()
    art.shape(rect(0, 0, W, H), weight=0, fill=Hatch(3.0, 0), name="night sky")

    # the moon and the bats before it; clouds and stars
    mx, my, mr = 432.0, 80.0, 60.0
    art.shape(circle(mx, my, mr, 60), weight=2, name="moon")
    art.shape(_bat(mx - 12, my - 10, 51.0), weight=1, fill=Hatch(2.0, 0), name="bat")           # a wing tip of each crosses the moon's edge:
    art.shape(_bat(mx + 33, my + 34, 24.0), weight=1, fill=Hatch(2.0, 0), name="small bat")    # they hang on it
    art.shape(_cloud([(18, 140, 48, 8.0), (50, 172, 64, 8.0), (32, 112, 80, 7.0)]), weight=2, name="cloud")
    art.shape(_cloud([(240, 336, 28, 7.0), (214, 304, 42, 7.0)]), weight=2, name="cloud")
    for x, y, r in ((190, 26, 8.0), (112, 126, 9.0), (34, 150, 8.0), (84, 176, 7.0), (498, 176, 8.0), (340, 84, 7.0)):
        art.shape(_spark(x, y, r), weight=1, name="star")

    # the fence
    ground = 286.0
    for y in (232.0, 264.0):
        art.shape(rect(-2, y, W + 4, 9.0), weight=1, name="rail")
    for i in range(21):
        x = -8.0 + 26.0 * i
        art.shape([(x, ground + 6), (x, 216), (x + 8, 204), (x + 16, 216), (x + 16, ground + 6)], weight=2, name="picket")

    # the ground: ruled with lines of its own
    art.shape(rect(-2, ground, W + 4, H - ground + 2), weight=2, name="ground")
    for k in range(1, 11):
        art.line([(0.0, ground + 6.0 * k), (W, ground + 6.0 * k)], weight=1, name="ground line")

    # the pumpkin
    cx, cy = 256.0, 196.0
    whole = _pumpkin(art, cx, cy, [(96.0, 38.0, 80.0), (63.0, 42.0, 89.0), (31.0, 42.0, 95.0), (0.0, 36.0, 98.0)], [2, 3, 3, 3], chin=cy + 60.0)
    eye = [(-84.0, -22.0), (-28.0, -10.0), (-50.0, -56.0)]
    for side in (1, -1):
        art.shape([(cx + side * a, cy + b) for a, b in eye], weight=1, fill=Hatch(2.0, 0), name="eye")
    art.shape([(cx - 22, cy + 18), (cx + 22, cy + 18), (cx, cy - 12)], weight=1, fill=Hatch(2.0, 0), name="nose")       # its corners reach the middle lobe's shading
    upper = smooth([(-94, 16), (-62, 32), (-30, 40), (0, 42), (30, 40), (62, 32), (94, 16)])
    lower = smooth([(94, 16), (74, 54), (42, 78), (0, 88), (-42, 78), (-74, 54), (-94, 16)])
    grin = Polygon([(cx + a, cy + b) for a, b in upper + lower[1:-1]])
    teeth = unary_union([box(cx + x0, cy + y0, cx + x1, cy + y1) for x0, x1, y0, y1 in ((-52, -30, 12, 58), (30, 52, 12, 58), (-12, 12, 70, 99))])
    art.shape(grin.difference(teeth), weight=1, fill=Hatch(2.0, 0), name="mouth")
    for tooth in grin.intersection(teeth).geoms:          # the teeth are left plain: no rib shading on them
        art.shape(tooth, weight=1, name="tooth")
    art.shape(whole, weight=3, opaque=False, name="pumpkin")

    # its stem and a curling tendril
    stem = smooth([(cx - 17, cy - 90), (cx - 12, cy - 108), (cx - 2, cy - 124), (cx + 14, cy - 134)]) + smooth([(cx + 34, cy - 124), (cx + 22, cy - 112), (cx + 17, cy - 90)])
    art.shape(stem, weight=3, fill=Hatch(4.0, 70), name="stem")
    curl = smooth([(cx - 14, cy - 94), (cx - 34, cy - 112), (cx - 56, cy - 118)]) + spiral(cx - 62, cy - 104, 15.0, 4.0, 1.4, a0=-68, clockwise=False)[1:]
    art.shape(LineString(curl).buffer(3.0), weight=1, name="tendril")

    # two small pumpkins
    for px, py, k in ((62.0, 300.0, 1.0), (454.0, 304.0, 0.88)):
        art.shape([(px - 5 * k, py - 26 * k), (px - 3 * k, py - 40 * k), (px + 7 * k, py - 41 * k), (px + 6 * k, py - 26 * k)], weight=2, fill=Hatch(2.0, 90), name="small stem")
        _pumpkin(art, px, py, [(30.0 * k, 17.0 * k, 23.0 * k), (15.0 * k, 17.0 * k, 27.0 * k), (0.0, 15.0 * k, 29.0 * k)], [0, 0, 0], fill=Hatch(4.0, 90), name="small pumpkin")
    return art.build()


# ---- heart --------------------------------------------------------------------------
def _heart(cx, cy, r, a=0.886, h=2.36):
    """A heart of two round lobes of radius r, their middles a * r either side of cx at
    the height cy, and straight sides down to the point h * r below cy. Its point is a
    true corner, so that its outline can be offset and stay a heart."""
    a, h = a * r, h * r
    start = math.degrees(math.atan2(-math.sqrt(r * r - a * a), -a))                # the cleft, seen from the right lobe's middle
    end = math.degrees(math.atan2(a, h) + math.asin(r / math.hypot(a, h)))         # where the straight side leaves the lobe
    right = arc(cx + a, cy, r, r, start, end, 40)
    return right + [(cx, cy + h)] + [(2 * cx - x, y) for x, y in right[::-1]]


def heart():
    """A large black heart pierced by an arrow that runs across the sheet; its outline
    echoes outwards in rings to the frame, and two small hearts fill the other corners."""
    art = Art()
    cx, cy, r = 259.5, 124.0, 70.0
    big = Polygon(_heart(cx, cy, r))
    page = box(0, 0, W, H)
    edge = page.boundary

    # the echoes: the heart's outline again and again, 7 apart, out to the frame; every
    # fourth one bold
    k = 1
    while True:
        ring = big.buffer(7.0 * k, join_style=2, mitre_limit=5.0).exterior
        cut = ring.intersection(page)
        if cut.is_empty:
            break
        for g in getattr(cut, "geoms", [cut]):
            if g.geom_type == "LineString" and g.length > 6.0 and max(g.interpolate(t, normalized=True).distance(edge) for t in (0.25, 0.5, 0.75)) > 4.0:
                art.line(list(g.coords), weight=2 if k % 4 == 0 else 1, name="echo")
        k += 1

    # the arrow, from the lower left to the upper right, behind the heart
    tail, tip = (30.0, 296.0), (492.0, 46.0)
    L = math.hypot(tip[0] - tail[0], tip[1] - tail[1])
    ux, uy = (tip[0] - tail[0]) / L, (tip[1] - tail[1]) / L
    nx, ny = -uy, ux

    def at(a, b):       # a along the shaft from the tail, b to its side
        return (tail[0] + a * ux + b * nx, tail[1] + a * uy + b * ny)

    art.line([at(0, 0), at(L - 40, 0)], weight=4, name="shaft")
    art.shape([at(L, 0), at(L - 58, 23), at(L - 44, 0), at(L - 58, -23)], weight=2, fill=Hatch(2.0, 0), name="arrowhead")
    for side in (1, -1):
        art.shape([at(8, 0), at(66, 0), at(48, 21 * side), at(-10, 21 * side)], weight=2, fill=Hatch(3.0, math.degrees(math.atan2(uy, ux)) + 50 * side), name="feather")

    # the heart: black, with a gleam along its left lobe (ruled, not ringed: the rows of
    # the ruling tie the gleam in)
    art.shape(big, weight=3, fill=Hatch(2.0, 0), name="heart")
    lobe = (cx - 0.886 * r, cy)
    band = big.buffer(-12.0).difference(big.buffer(-26.0))
    wedge = Polygon([lobe] + [(lobe[0] + 3 * r * math.cos(math.radians(t)), lobe[1] + 3 * r * math.sin(math.radians(t))) for t in range(170, 251, 10)])
    gleam = band.intersection(wedge).buffer(-3.0).buffer(3.0)
    art.shape(gleam, weight=1, name="gleam")

    # two small hearts in the corners the arrow leaves free: a black band, white within
    for hx, hy, hr in ((68.0, 52.0, 24.0), (451.0, 264.0, 24.0)):
        art.shape(_heart(hx, hy, hr), weight=3, fill=Contour(2.0, rings=6), name="small heart")
    return art.build()


PICTURES = [
    ("snowflake", "Snowflake", "A six-armed snow crystal and falling snow on a night sky.", snowflake),
    ("christmas-tree", "Christmas Tree", "A decorated tree with presents, a window and a fireplace.", christmas_tree),
    ("jack-o-lantern", "Jack-o'-Lantern", "A grinning pumpkin under a full moon with bats.", jack_o_lantern),
    ("heart", "Heart", "A heart pierced by an arrow, echoing out to the frame.", heart),
]
