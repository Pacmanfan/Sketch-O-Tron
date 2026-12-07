"""Vehicles: a steam locomotive, a vintage car, a hot-air balloon and a biplane.

Poster pictures: a dark subject built from a few large masses (black, a dark tone, a
mid tone, white) with bold outlines, on a light ruled sky with clouds and a strip of
ground. Every shape is written here from general knowledge of what the thing looks
like; nothing is traced or copied.
"""
import math

from shapely.geometry import LineString, MultiPoint, Polygon, box
from shapely.ops import substring, unary_union

from .engine import Art, Contour, Hatch, H, W, arc, circle, ellipse, rect, smooth

BLACK = 2.0     # hatch spacing that reads as solid black


def black(a0, a1, weight=2, upright=False, spacing=BLACK):
    """Solid black for a shape with two straight parallel edges at a0 and a1 (y of level
    edges; x of upright ones with upright=True) and an outline of `weight` passes: rows
    along those edges, spaced so that the first and the last lie against the outline and
    no white sliver is left beside either."""
    clear = (weight - 1) / 2.0 * 1.5 + 0.75 + 0.05 if weight else 0.65
    lo, hi = a0 + clear, a1 - clear
    n = max(1, math.ceil((hi - lo) / spacing - 0.05))
    sp = (hi - lo) / n
    return Hatch(sp, 90, phase=(-lo) % sp) if upright else Hatch(sp, 0, phase=lo % sp)


def blob(parts):
    """The union of circles and ellipses (cx, cy, rx[, ry]): a cloud, a puff of smoke, a tree."""
    return unary_union([Polygon(ellipse(p[0], p[1], p[2], p[3] if len(p) > 3 else p[2])) for p in parts])


def billow(art, parts, weight=2, curl=0.7, fill=None, name="cloud"):
    """A cloud or a trail of smoke: the union of the puffs (cx, cy, r), white, and where
    two puffs meet the later one's edge carried on a little way inside the earlier one."""
    discs = [Polygon(circle(cx, cy, r, start=180.0)) for cx, cy, r in parts]
    art.shape(unary_union(discs), weight=weight, fill=fill, name=name)
    for j in range(1, len(parts)):
        others = unary_union(discs[:j] + discs[j + 1:])
        hidden = LineString(discs[j].exterior.coords).intersection(others)
        for piece in (hidden.geoms if hasattr(hidden, "geoms") else [hidden]):
            if piece.is_empty or piece.geom_type != "LineString" or piece.length < 4.0:
                continue
            n = min(curl * parts[j][2], piece.length / 2.0)
            for end, part in ((piece.coords[0], substring(piece, 0.0, n)), (piece.coords[-1], substring(piece, piece.length - n, piece.length))):
                # only where the other puff of this cusp is an earlier one
                partner = [i for i, (cx, cy, r) in enumerate(parts) if i != j and abs(math.hypot(end[0] - cx, end[1] - cy) - r) < 0.3]
                if partner and max(partner) < j:
                    art.line(list(part.coords), weight=1, name=name + " curl")


def cloud(parts, floor):
    """A fair-weather cloud: puffs (cx, cy, r) with a level underside at y = floor."""
    slab = box(parts[0][0], floor - 0.6 * min(p[2] for p in parts), parts[-1][0], floor + 1.0)     # no notches between the puffs
    return Polygon(blob(parts).union(slab).intersection(box(-100.0, -100.0, W + 100.0, floor)).exterior)


def rule(art, x0, x1, y0, y1, spacing, name="sky"):
    """Level lines from x0 to x1, `spacing` apart: a ruled sky. Laid first, they are cut
    by every shape put over them and end on its outline. (Lines, not a Hatch: the rows of
    a widely spaced hatch are joined inside its region, which shows as slanting strokes
    where the region's edge is a cloud's or a dome's.)"""
    y = y0
    while y < y1:
        art.line([(x0, y), (x1, y)], weight=1, name=name)
        y += spacing


def wheel(art, cx, cy, r, spokes, tyre=4, spoke=2, hub=6.0, phase=0.0, name="wheel"):
    """A spoked wheel: a bold tyre, a white disc, dark spokes and a black hub."""
    art.shape(circle(cx, cy, r), weight=tyre, name=name)
    for k in range(spokes):
        a = math.radians(phase + 360.0 * k / spokes)
        art.line([(cx, cy), (cx + r * math.cos(a), cy + r * math.sin(a))], weight=spoke, name=name + " spoke")
    art.shape(circle(cx, cy, hub), weight=1, fill=Hatch(BLACK, 0), name=name + " hub")


# ---- steam locomotive -------------------------------------------------------------------
def steam_locomotive():
    """A ten-wheeler heading right with its tender, on a track right across the sheet,
    its smoke trailing back across the sky."""
    art = Art()
    rail = 302.0
    rule(art, 0, W, 9.0, rail - 4, 9.0)
    # smoke: puffs that grow as they trail back from the chimney
    puffs = [(422, 83, 9), (417, 68, 12), (406, 53, 16), (387, 44, 19), (361, 47, 18), (335, 37, 24), (303, 50, 21), (271, 37, 28),
             (237, 52, 23), (201, 39, 31), (161, 56, 26), (121, 41, 34), (79, 60, 28), (37, 45, 37), (-10, 62, 34)]
    billow(art, puffs, weight=2, name="smoke")
    # the track: the rail is the top of the ground, sleepers under it
    art.shape(rect(-10, rail, W + 20, 80), weight=3, fill=Hatch(5.0, 0, kind="scallop", amp=-2.5, length=10, shift=0.5), name="ground")
    x = 5.0
    while x < W:
        art.shape(rect(x, rail + 3.5, 12, 8), weight=1, fill=black(rail + 3.5, rail + 11.5, 1), name="sleeper")
        x += 23.0
    # tender
    art.shape(smooth([(-6, 184), (14, 170), (38, 164), (62, 168), (84, 176), (98, 184)]) + [(98, 190), (-6, 190)], weight=2, fill=Hatch(BLACK, 45), name="coal")
    art.shape(rect(-6, 182, 106, 64, 4), weight=3, fill=Hatch(3.2, 90), name="tender")
    art.shape(rect(-6, 244, 112, 12), weight=2, fill=black(244, 256), name="tender frame")
    for cx in (26, 76):
        wheel(art, cx, 280.5, 18, 6, tyre=3, spoke=1, hub=5, phase=30, name="tender wheel")
    # engine: frame and footplate
    art.shape(rect(108, 232, 364, 16), weight=2, fill=black(232, 248), name="footplate")
    # boiler, smokebox, chimney, domes
    art.shape(rect(411, 100, 22, 56), weight=3, fill=black(411, 433, 3, upright=True), name="chimney")
    art.shape(rect(403, 92, 38, 12, 4), weight=3, fill=black(92, 104, 3), name="chimney cap")
    art.shape(rect(439, 129, 17, 20, 3), weight=2, name="headlamp")
    art.shape(rect(198, 152, 212, 82), weight=3, fill=black(152, 234, 3), name="boiler")
    bands = (250, 306, 362)
    for bx in bands + (404,):
        art.shape(rect(bx - 3, 155, 6, 76), weight=1, name="boiler band")
    for x0, x1 in zip((198,) + bands, bands + (404,)):
        art.shape(rect(x0 + 9, 166, x1 - x0 - 18, 6, 3), weight=1, name="boiler highlight")
    art.shape(arc(306, 154, 19, 30, 180, 360) + [(325, 160), (287, 160)], weight=3, fill=black(120, 160, 3), name="steam dome")
    art.shape(arc(362, 154, 13, 18, 180, 360) + [(375, 160), (349, 160)], weight=3, fill=black(120, 160, 3), name="sand dome")
    art.shape(rect(410, 146, 44, 90, 5), weight=3, fill=black(410, 454, 3, upright=True), name="smokebox")
    # cab
    art.shape(rect(112, 122, 90, 124), weight=3, fill=Hatch(3.2, 90), name="cab")
    art.shape(rect(130, 140, 54, 44, 4), weight=2, name="cab window")
    art.shape(rect(100, 112, 114, 13, 5), weight=3, fill=black(112, 125, 3), name="cab roof")
    # front: buffer beam and cowcatcher
    art.shape(rect(462, 232, 12, 30), weight=2, fill=black(462, 474, upright=True), name="buffer beam")
    art.shape([(468, 250), (476, 250), (510, 299), (468, 299)], weight=3, fill=Hatch(5.0, -55), name="cowcatcher")
    # wheels
    for cx in (404, 446):
        wheel(art, cx, 282.5, 16, 6, tyre=3, spoke=1, hub=5, phase=30, name="leading wheel")
    drivers = (196, 272, 348)
    for cx in drivers:
        wheel(art, cx, 263.5, 34, 8, tyre=4, spoke=2, hub=7, phase=22.5, name="driving wheel")
    # cylinder and rods
    pins = [(cx - 14, 263.5 + 9) for cx in drivers]
    art.line([(402, 258), pins[1]], weight=3, name="connecting rod")
    art.shape(rect(398, 244, 52, 26, 4), weight=3, fill=black(244, 270, 3), name="cylinder")
    art.shape(rect(405, 250, 38, 5, 2.5), weight=1, name="cylinder highlight")
    art.shape(rect(pins[0][0] - 7, pins[0][1] - 4.5, pins[2][0] - pins[0][0] + 14, 9, 4.5), weight=2, fill=black(pins[0][1] - 4.5, pins[0][1] + 4.5), name="coupling rod")
    return art.build()


# ---- vintage car ------------------------------------------------------------------------
def vintage_car():
    """A touring car of the 1920s heading right, hood up, its driver at the wheel, on a
    country road between two trees."""
    art = Art()
    far, near, ground = 242.0, 322.0, 304.0      # the road's far and near edge, where the wheels stand
    rule(art, 0, W, 9.0, far - 4, 9.0)
    art.shape(cloud([(52, 52, 15), (76, 42, 21), (104, 48, 17), (126, 56, 11)], 62), weight=2, name="cloud")
    art.shape(cloud([(372, 40, 13), (394, 32, 19), (420, 36, 17), (444, 44, 12)], 50), weight=2, name="cloud")
    hills = smooth([(0, 190), (60, 174), (130, 186), (210, 168), (300, 182), (380, 170), (450, 184), (519, 168)]) + [(519, far), (0, far)]
    art.shape(hills, weight=2, fill=Hatch(6.0, 25), name="hills")
    for tx, ty, r in ((22, 184, 30), (497, 188, 28)):
        art.shape(rect(tx - 4, ty + r - 6, 8, far - ty - r + 6), weight=2, fill=black(tx - 4, tx + 4, upright=True), name="trunk")
        art.shape(blob([(tx - 11, ty + 5, r * 0.66), (tx + 11, ty + 7, r * 0.66), (tx, ty - 11, r * 0.7)]), weight=2, fill=Hatch(3.0, 60), name="tree")
    art.shape(rect(-10, far, W + 20, 200), weight=2, name="road")
    grass = [(-10, near)]
    for k, x in enumerate(range(-4, 531, 7)):      # blades of uneven height
        grass.append((x, near + (5 if k % 2 else (-5, -1, -7, -3, -6, 0, -4)[(k // 2) % 7])))
    art.shape(grass + [(W + 10, H + 10), (-10, H + 10)], weight=2, fill=Hatch(3.5, 90), name="verge")
    art.shape(ellipse(272, ground + 3, 190, 7), weight=1, fill=Hatch(BLACK, 0), name="shadow")
    fx, rx, cy, r = 412.0, 132.0, ground - 44.0, 44.0      # front and rear wheel
    # inside the car, seen through the open side: seats, the driver, the steering wheel
    for x0 in (126, 204):
        art.shape(smooth([(x0, 166), (x0 - 1, 142), (x0 + 5, 133), (x0 + 17, 133), (x0 + 23, 142), (x0 + 24, 166)]), weight=2, fill=Hatch(3.5, 45), name="seat")
    art.line([(264, 144), (286, 162)], weight=2, name="steering column")
    art.line([(256, 133), (272, 155)], weight=3, name="steering wheel")
    driver = unary_union([Polygon([(226, 168), (227, 144), (234, 136), (246, 136), (252, 143), (254, 168)]), Polygon(circle(241, 124, 9.5)),
                          Polygon([(231, 120), (234, 113), (246, 111), (254, 115), (261, 121)]),
                          LineString([(247, 143), (262, 144)]).buffer(3.5)])
    art.shape(driver, weight=2, fill=Hatch(BLACK, 90), name="driver")
    # windscreen, hood and its bow
    art.shape([(277, 156), (286, 156), (283, 98), (276, 98)], weight=2, name="windscreen")
    top = smooth([(297, 100), (292, 90), (268, 86), (220, 84), (160, 84), (118, 88), (93, 100), (81, 121), (78, 142), (82, 162)])
    art.shape(top + [(124, 162), (124, 117), (138, 101), (220, 100), (268, 101), (291, 105)], weight=3, fill=Hatch(BLACK, 0), name="hood")
    art.shape(ellipse(101, 131, 11, 10), weight=2, name="hood window")
    art.line([(196, 98), (200, 160)], weight=2, name="hood bow")
    # body
    tub = Polygon(smooth([(96, 158), (89, 192), (95, 240)]) + [(300, 240), (300, 152), (284, 152), (270, 158)])
    art.shape(tub, weight=3, fill=Hatch(3.0, 0), name="body")
    for x0, x1 in ((150, 196), (224, 270)):
        door = Polygon(rect(x0, 140, x1 - x0, 94, 8))
        art.shape(door.difference(door.buffer(-5.5)).intersection(tub.buffer(-3.0)), weight=1, name="door")
    art.shape([(300, 152), (408, 156), (408, 240), (300, 240)], weight=3, fill=Hatch(3.0, 0), name="bonnet")
    for k in range(7):
        art.shape(rect(318 + 12 * k, 176, 5.5, 46, 2.7), weight=1, name="louvre")
    art.shape(rect(406, 146, 16, 94, 3), weight=3, name="radiator")
    art.shape(rect(410, 139, 8, 8), weight=2, fill=Hatch(BLACK, 0), name="radiator cap")
    # headlamp on its stalk
    art.line([(440, 194), (436, 214)], weight=2, name="lamp stalk")
    art.shape(arc(445, 179, 15, 15, 90, 270) + [(454, 164), (454, 194)], weight=2, fill=Hatch(BLACK, 90), name="headlamp")
    art.shape(rect(454, 163, 7, 32, 2), weight=2, name="lamp glass")
    # spare wheel at the back, seen edge on
    art.shape(rect(68, 168, 17, 78, 8), weight=2, fill=black(68, 85, upright=True), name="spare wheel")
    # wheels, mudguards, running board
    for cx in (rx, fx):
        art.shape(circle(cx, cy, r - 4.5), weight=6, name="tyre")       # two bold rings side by side: a tyre 13 wide
        art.shape(circle(cx, cy, r - 10.5), weight=3, name="rim")
        for k in range(10):
            a = math.radians(18 + 36 * k)
            art.line([(cx, cy), (cx + (r - 4.5) * math.cos(a), cy + (r - 4.5) * math.sin(a))], weight=2, name="spoke")
        art.shape(circle(cx, cy, 9), weight=2, fill=Hatch(BLACK, 0), name="hub")
    art.line(arc(fx, cy, 55, 55, -8, -160, 40) + [(356, 250)], weight=7, name="front mudguard")
    art.line([(184, 250)] + arc(rx, cy, 55, 55, -20, -176, 40), weight=7, name="rear mudguard")
    art.shape(rect(180, 246, 180, 8, 2), weight=2, fill=black(246, 254), name="running board")
    return art.build()


# ---- hot-air balloon --------------------------------------------------------------------
def balloon(art, cx, top, R, gores, wicker=True, name="balloon"):
    """A hot-air balloon: a ball of radius R with its crown at (cx, top), drawn in to a
    mouth below; `gores` (odd) upright gores, black and white in turn, that follow its
    roundness (meridians of the ball); a skirt, ropes and a basket."""
    cy = top + R
    m, ym = 0.15 * R, cy + 1.36 * R                      # the mouth's half width and height
    hull = MultiPoint(circle(cx, cy, R, n=96) + [(cx - m, ym), (cx + m, ym)]).convex_hull
    art.shape(hull, weight=0, name=name)                 # white: hides the sky behind
    ys = [top + (ym - top) * i / 60.0 for i in range(61)]
    wide = [0.0] + [LineString([(cx - 2 * R, y), (cx + 2 * R, y)]).intersection(hull).length / 2.0 for y in ys[1:-1]] + [m]
    step = 180.0 / (gores + 1)
    sines = [-1.6] + [math.sin(math.radians(step * (k - (gores - 2) / 2.0))) for k in range(gores - 1)] + [1.6]
    for k in range(gores):
        left = [(cx + w * sines[k], y) for w, y in zip(wide, ys)]
        right = [(cx + w * sines[k + 1], y) for w, y in zip(wide, ys)]
        gore = Polygon(left + right[::-1]).buffer(0).intersection(hull)
        art.shape(gore, weight=1, fill=Hatch(BLACK, 0) if k % 2 == 0 else None, name=name + " gore")
    art.shape(hull, weight=3 if R > 60 else 2, opaque=False, name=name)
    # skirt, ropes, basket
    ys2, bw, yb, bh = ym + 0.1 * R, 0.19 * R, ym + 0.36 * R, 0.27 * R
    art.shape([(cx - m, ym), (cx + m, ym), (cx + 0.8 * m, ys2), (cx - 0.8 * m, ys2)], weight=2, fill=Hatch(BLACK, 0), name=name + " skirt")
    for f in ((-1.0, 1.0) if not wicker else (-1.0, -0.33, 0.33, 1.0)):
        art.line([(cx + 0.8 * m * f, ys2), (cx + bw * f, yb)], weight=2 if abs(f) == 1.0 and wicker else 1, name=name + " rope")
    if wicker:
        art.shape(rect(cx - bw, yb, 2 * bw, bh, 3), weight=3, fill=[Hatch(4.0, 45), Hatch(4.0, -45)], name=name + " basket")
        art.shape(rect(cx - bw - 2.5, yb - 3, 2 * bw + 5, 7, 3), weight=2, fill=black(yb - 3, yb + 4), name=name + " basket rim")
    else:
        art.shape(rect(cx - bw, yb, 2 * bw, bh, 1.5), weight=2, fill=Hatch(BLACK, 0), name=name + " basket")


def hot_air_balloon():
    """One big striped balloon and three far ones over hills and a patchwork of fields."""
    art = Art()
    rule(art, 0, W, 8.0, 304, 8.0)
    art.shape(cloud([(30, 190, 13), (52, 180, 19), (78, 186, 15), (98, 193, 9)], 199), weight=2, name="cloud")
    art.shape(cloud([(286, 222, 12), (306, 212, 18), (332, 214, 20), (358, 222, 12)], 229), weight=2, name="cloud")
    art.shape(cloud([(436, 58, 12), (456, 48, 17), (480, 52, 15), (500, 60, 10)], 66), weight=2, name="cloud")
    # the land: far hills, a patchwork of fields with trees along its hedges, a meadow in front
    far = smooth([(0, 270), (56, 256), (118, 272), (186, 292), (290, 294), (370, 278), (450, 260), (519, 250)]) + [(519, H), (0, H)]
    art.shape(far, weight=2, fill=Hatch(6.0, 20), name="far hills")
    mid = Polygon(smooth([(0, 298), (80, 286), (180, 302), (290, 310), (400, 298), (519, 284)]) + [(519, H), (0, H)])
    edges = [-20, 104, 236, 356, 540]           # the hedges between the fields, where they meet the meadow
    tones = [Hatch(4.0, -35), Hatch(4.5, 55), Hatch(4.0, -20), Hatch(4.5, 70)]
    for k in range(4):
        strip = Polygon([(edges[k] + 26, 250), (edges[k + 1] + 26, 250), (edges[k + 1], H), (edges[k], H)])
        art.shape(mid.intersection(strip), weight=2, fill=tones[k], name="field")
    for tx, ty, r in ((52, 286, 8), (66, 283, 10), (300, 303, 8), (314, 301, 10), (328, 304, 7), (452, 286, 9), (468, 282, 11), (484, 286, 8)):
        art.shape(circle(tx, ty, r), weight=2, fill=Hatch(BLACK, 0), name="tree")
    near = smooth([(0, 326), (120, 316), (260, 330), (380, 322), (519, 332)]) + [(519, H), (0, H)]
    art.shape(near, weight=2, fill=Hatch(3.0, 60), name="meadow")
    # the balloons, the far ones first
    balloon(art, 462, 150, 26, 3, wicker=False, name="far balloon")
    balloon(art, 62, 60, 18, 3, wicker=False, name="farthest balloon")
    balloon(art, 372, 42, 46, 5, wicker=False, name="second balloon")
    balloon(art, 178, 17, 87, 7, name="balloon")
    return art.build()


# ---- biplane ----------------------------------------------------------------------------
def biplane():
    """A biplane with a radial engine flying towards the right and the viewer, seen from
    a little above: both wings, their struts and wires, the striped rudder, over a
    range of mountains.

    The aeroplane is a small model in space (metres; x to the nose, y to its left wing,
    z up), projected without perspective, so its proportions hold whichever way it is
    turned."""
    art = Art()
    az, el, bank, climb = math.radians(-55.0), math.radians(15.0), math.radians(-4.0), math.radians(4.0)
    S, ox, oy = 60.0, 280.0, 158.0

    def P(x, y, z):
        """Where a point of the aeroplane is on the sheet: banked and climbing, then seen
        from `az` round from its nose and `el` above."""
        y, z = y * math.cos(bank) - z * math.sin(bank), y * math.sin(bank) + z * math.cos(bank)
        x, z = x * math.cos(climb) - z * math.sin(climb), x * math.sin(climb) + z * math.cos(climb)
        X = -x * math.sin(az) + y * math.cos(az)
        Y = x * math.sin(el) * math.cos(az) + y * math.sin(el) * math.sin(az) - z * math.cos(el)
        return (ox + S * X, oy + S * Y)

    def PP(points):
        return [P(*q) for q in points]

    def planform(le, te, half, z0, rise, tip=0.5, n=10):
        """A wing seen from above: leading and trailing edge at x = le, te, tips rounded;
        z0 at the middle, rising by `rise` a metre towards the tips."""
        c, hc = (le + te) / 2.0, (le - te) / 2.0
        pts = []
        for k in range(n + 1):          # the left tip, from the leading edge round to the trailing edge
            a = math.pi * k / n
            pts.append((c + hc * math.cos(a), half - tip + tip * math.sin(a)))
        for k in range(n + 1):          # the right tip, back to the leading edge
            a = math.pi * k / n
            pts.append((c - hc * math.cos(a), -(half - tip) - tip * math.sin(a)))
        pts.insert(n + 1, (te, 0.0))
        pts.append((le, 0.0))
        return [(x, y, z0 + rise * abs(y)) for x, y in pts]

    def wing(le, te, half, z0, rise, thick, tone, name, bands=()):
        """A wing as a slab: its edge white (the light on its leading edge), its top toned."""
        top = planform(le, te, half, z0 + thick, rise)
        low = planform(le, te, half, z0, rise)
        halves = []
        for side in (1, -1):
            pts = [q for q in top + low if q[1] * side >= 0]
            halves.append(MultiPoint(PP(pts)).convex_hull)
        art.shape(unary_union(halves), weight=3, name=name)
        face = Polygon(PP(top))
        art.shape(face, weight=1, fill=tone, name=name + " top")
        for y0, y1 in bands:
            band = Polygon(PP([(le + 1, y0, z0 + thick + rise * abs(y0)), (le + 1, y1, z0 + thick + rise * abs(y1)),
                               (te - 1, y1, z0 + thick + rise * abs(y1)), (te - 1, y0, z0 + thick + rise * abs(y0))]))
            art.shape(band.intersection(face.buffer(-1.5)), weight=1, name=name + " band")

    def ring(x, cy, cz, r, n=40, ry=None):
        """A circle across the fuselage (in the plane x = const)."""
        ry = r if ry is None else ry
        return [(x, cy + ry * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n)) for k in range(n)]

    def disc(cx, cy, cz, r, n=32):
        """A circle on the aeroplane's side (in a plane y = const)."""
        return PP([(cx + r * math.cos(2 * math.pi * k / n), cy, cz + r * math.sin(2 * math.pi * k / n)) for k in range(n)])

    chord = math.degrees(math.atan2(P(1, 0, 0)[1] - P(0, 0, 0)[1], P(1, 0, 0)[0] - P(0, 0, 0)[0]))
    ribs = Hatch(3.0, chord)

    # sky, clouds, mountains with snow on them, forest in front
    rule(art, 0, W, 9.0, 300, 9.0)
    art.shape(cloud([(36, 262, 15), (62, 250, 23), (96, 244, 27), (132, 252, 21), (158, 264, 13)], 274), weight=2, name="cloud")
    art.shape(cloud([(436, 226, 12), (458, 216, 19), (486, 220, 17), (508, 230, 11)], 237), weight=2, name="cloud")
    art.shape(cloud([(118, 34, 11), (138, 26, 16), (162, 30, 14), (182, 38, 9)], 44), weight=2, name="cloud")
    peaks = [(-10, 296), (26, 266), (56, 244), (82, 268), (104, 280), (138, 258), (168, 288), (214, 304), (300, 310), (372, 302),
             (410, 280), (440, 254), (462, 274), (490, 248), (530, 276)]
    range_ = Polygon(peaks + [(530, H + 10), (-10, H + 10)])
    art.shape(range_, weight=2, fill=Hatch(5.0, 62), name="mountains")
    for px, py in ((56, 244), (138, 258), (440, 254), (490, 248)):
        snow = Polygon([(px - 40, py - 6), (px + 40, py - 6), (px + 40, py + 10), (px + 19, py + 17), (px + 9, py + 10), (px, py + 18), (px - 9, py + 10),
                        (px - 19, py + 17), (px - 40, py + 10)])
        art.shape(snow.intersection(range_), weight=2, name="snow")
    forest = smooth([(0, 322), (100, 312), (220, 326), (340, 318), (450, 328), (519, 318)]) + [(519, H), (0, H)]
    art.shape(forest, weight=2, fill=Hatch(5.0, 0, kind="scallop", amp=-3.5, length=9, shift=0.5), name="forest")

    # far half of the tailplane, undercarriage, lower wing, far struts
    tail = smooth([(-3.25, 0.0), (-3.45, 0.9), (-3.75, 1.45), (-4.15, 1.55), (-4.4, 1.3), (-4.45, 0.0)], step=0.1)
    art.shape(PP([(x, y, 0.3) for x, y in tail]), weight=2, fill=ribs, name="tailplane")
    for side in (1, -1):
        hub = (1.2, 0.95 * side, -1.55)
        art.line(PP([(1.6, 0.4 * side, -0.4), hub, (0.7, 0.4 * side, -0.4)]), weight=3, name="leg")
    art.line(PP([(1.2, 0.95, -1.55), (1.2, -0.95, -1.55)]), weight=2, name="axle")
    for side in (1, -1):
        art.shape(disc(1.2, 0.95 * side, -1.55, 0.37), weight=3, fill=Hatch(BLACK, 0), name="wheel")
        art.shape(disc(1.2, 0.95 * side, -1.55, 0.14, n=16), weight=1, name="wheel hub")
    wing(0.85, -0.45, 4.3, -0.55, 0.05, 0.14, ribs, "lower wing")
    struts = [((0.55, -0.41), (1.0, 1.45)), ((-0.25, -0.41), (0.25, 1.45))]         # (x, z) at the lower and at the upper wing
    y_s = 3.2

    def bay(side):
        for (x0, z0), (x1, z1) in struts:
            art.line(PP([(x0, y_s * side, z0 + 0.05 * y_s), (x1, y_s * side, z1 + 0.04 * y_s)]), weight=3, name="strut")
        (x0, z0), (x1, z1) = struts[0]
        art.line(PP([(x0, y_s * side, z0 + 0.05 * y_s), (x1, 0.5 * side, z1)]), weight=1, name="wire")
        art.line(PP([(x1, y_s * side, z1 + 0.04 * y_s), (x0, 0.5 * side, z0)]), weight=1, name="wire")

    bay(1)
    # fuselage
    stations = [(2.5, 0.60, 0.60, 0.05), (1.9, 0.64, 0.64, 0.05), (1.0, 0.50, 0.56, 0.05), (0.0, 0.47, 0.56, 0.06), (-1.5, 0.37, 0.47, 0.08),
                (-3.0, 0.20, 0.32, 0.12), (-4.3, 0.05, 0.16, 0.14)]            # x, half width, half height, height of the middle
    body = []
    for x, hw, hh, zc in stations:
        body += ring(x, 0.0, zc, hh, n=24, ry=hw)
    hull = MultiPoint(PP(body)).convex_hull
    art.shape(hull, weight=3, fill=Hatch(BLACK, 0), name="fuselage")
    cowl = Polygon(PP(ring(1.80, 0.0, 0.05, 0.66))).difference(Polygon(PP(ring(1.94, 0.0, 0.05, 0.66))))     # a band round the cowling
    art.shape(cowl.intersection(hull.buffer(-2.5)), weight=1, name="cowl band")
    # fin and rudder, near half of the tailplane
    fin = smooth([(-3.1, 0.38), (-3.75, 1.2), (-4.15, 1.5), (-4.6, 1.42), (-4.85, 0.9), (-4.75, 0.2), (-4.4, -0.02)], step=0.1)
    fin2 = Polygon(PP([(x, 0.0, z) for x, z in fin]))
    art.shape(fin2, weight=3, fill=Hatch(BLACK, 0), name="fin")
    for x0, x1 in ((-4.30, -4.05), (-5.0, -4.55)):
        stripe = Polygon(PP([(x0, 0.0, -0.5), (x1, 0.0, -0.5), (x1, 0.0, 2.0), (x0, 0.0, 2.0)]))
        art.shape(stripe.intersection(fin2.buffer(-2.5)), weight=1, name="rudder stripe")
    art.shape(PP([(x, -y, 0.3) for x, y in tail]), weight=2, fill=ribs, name="tailplane")
    # the pilot behind a small windscreen, the engine
    art.shape(PP([(-0.66, 0.0, 0.55), (-0.56, 0.0, 0.9), (-0.44, 0.0, 0.9), (-0.38, 0.0, 0.55)]), weight=2, name="windscreen")
    hx, hy = P(-1.08, 0.0, 0.85)
    art.shape(circle(hx, hy, 0.24 * S), weight=2, fill=Hatch(BLACK, 0), name="pilot")
    art.shape(PP(ring(2.5, 0.0, 0.05, 0.6)), weight=2, name="engine")
    for k in range(7):
        a = 2 * math.pi * k / 7 + 0.3
        art.line(PP([(2.5, 0.0, 0.05), (2.5, 0.6 * math.cos(a), 0.05 + 0.6 * math.sin(a))]), weight=3, name="cylinder")
    # cabane struts, near struts, upper wing
    for x in (1.0, 0.2):
        art.line(PP([(x, -0.42, 0.55), (x, -0.55, 1.45)]), weight=2, name="cabane")
        art.line(PP([(x, 0.42, 0.55), (x, 0.55, 1.45)]), weight=2, name="cabane")
    bay(-1)
    # the roundel on the fuselage's side, put on last so that no strut or wire is seen across it (on the black they do not show)
    art.shape(disc(-1.75, -0.38, 0.09, 0.38), weight=2, fill=Contour(1.8, inset=7.5), name="roundel")      # a white ring about a black middle
    wing(1.35, -0.05, 4.7, 1.45, 0.04, 0.14, ribs, "upper wing", bands=((3.55, 3.95), (-3.55, -3.95)))
    # the propeller: two blades and the circle they sweep
    R = 1.3
    for side in (1, -1):
        a = math.radians(20.0)
        sweep = [math.radians(90.0 * side - 20.0 - d) for d in range(0, 61, 5)]          # the way the tip has come
        art.line(PP([(2.72, R * math.cos(t), 0.05 + R * math.sin(t)) for t in sweep]), weight=1, name="propeller sweep")
        ty, tz = math.sin(a) * side, math.cos(a) * side
        blade = []
        for k in list(range(21)) + list(range(20, -1, -1)):
            t = math.pi * k / 20.0
            along, across = R * (1 - math.cos(t)) / 2.0, 0.17 * math.sin(t) * (1 if len(blade) < 21 else -1)
            blade.append((2.72, ty * along - tz * across, 0.05 + tz * along + ty * across))
        art.shape(PP(blade), weight=2, fill=Hatch(BLACK, 90), name="propeller")
    art.shape(PP(ring(2.74, 0.0, 0.05, 0.2, n=20)), weight=2, fill=Hatch(BLACK, 0), name="propeller boss")
    return art.build()


PICTURES = [
    ("steam-locomotive", "Steam Locomotive", "A steam engine and tender, smoke trailing across the sky.", steam_locomotive),
    ("vintage-car", "Vintage Car", "A 1920s touring car with its hood up on a country road.", vintage_car),
    ("hot-air-balloon", "Hot-Air Balloon", "A striped balloon and three far ones over hills and fields.", hot_air_balloon),
    ("biplane", "Biplane", "A radial-engined biplane in flight over the mountains.", biplane),
]
