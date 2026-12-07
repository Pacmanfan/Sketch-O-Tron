"""One-line classics: each is a single stroke that never goes back over itself.

Drawn with Art(unicursal=True): where the route has to pass a line again it draws one
more pass beside it instead, so bold lines are simply lines the stroke passes several
times, side by side.
"""
import math

from shapely.geometry import LineString, Point, Polygon
from shapely.ops import nearest_points, substring, unary_union

from .engine import Art, Contour, Hatch, H, W, arc, circle, close, ellipse, mirror, move, rect, rotate, scale, smooth, spiral


class Rng:
    """A small generator of its own, so the pictures are the same on every machine."""

    def __init__(self, seed):
        self.s = seed & 0xFFFFFFFF or 1

    def next(self):
        s = self.s
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= s >> 17
        s ^= (s << 5) & 0xFFFFFFFF
        self.s = s
        return s

    def below(self, n):
        return self.next() % n

    def unit(self):
        return self.next() / 4294967296.0


def maze():
    """A maze with one way in, at the corner where the stylus enters, and a star to find
    in a room in the middle. Its walls are bold: the stroke runs along each four times."""
    nx, ny = 32, 21
    weight = 4
    half = (weight - 1) / 2.0 * 1.5              # the walls' half width between their outer passes
    cx, cy = (W - 2 * half) / nx, (H - 2 * half) / ny
    gx = [0.0] + [half + i * cx for i in range(1, nx)] + [W]     # wall lines; the frame is the outer wall
    gy = [0.0] + [half + j * cy for j in range(1, ny)] + [H]
    room = {(i, j) for i in range(14, 18) for j in range(9, 12)}
    rng = Rng(20261206)
    seen = set(room)
    open_r = set()       # (i, j): no wall between cell (i, j) and (i + 1, j)
    open_d = set()       # (i, j): no wall between cell (i, j) and (i, j + 1)
    for (i, j) in room:
        if (i + 1, j) in room:
            open_r.add((i, j))
        if (i, j + 1) in room:
            open_d.add((i, j))
    stack = sorted(room)
    for k in range(len(stack) - 1, 0, -1):       # the room's cells in a mixed order
        m = rng.below(k + 1)
        stack[k], stack[m] = stack[m], stack[k]
    while stack:
        i, j = stack[-1]
        nb = [(a, b) for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)) if 0 <= a < nx and 0 <= b < ny and (a, b) not in seen]
        if not nb:
            stack.pop()
            continue
        a, b = nb[rng.below(len(nb))]
        seen.add((a, b))
        if a != i:
            open_r.add((min(a, i), j))
        else:
            open_d.add((i, min(b, j)))
        stack.append((a, b))
    art = Art(unicursal=True, frame=weight, gap=(0.0, gx[1]))
    for j in range(ny - 1):                      # level walls, in runs
        i = 0
        while i < nx:
            if (i, j) in open_d:
                i += 1
                continue
            k = i
            while k < nx and (k, j) not in open_d:
                k += 1
            art.line([(gx[i], gy[j + 1]), (gx[k], gy[j + 1])], weight=weight, name="wall")
            i = k
    for i in range(nx - 1):                      # upright walls
        j = 0
        while j < ny:
            if (i, j) in open_r:
                j += 1
                continue
            k = j
            while k < ny and (i, k) not in open_r:
                k += 1
            art.line([(gx[i + 1], gy[j]), (gx[i + 1], gy[k])], weight=weight, name="wall")
            j = k
    # the star in the room, on a stalk from the room's floor
    sx, sy = (gx[14] + gx[18]) / 2, (gy[9] + gy[12]) / 2 - 2
    star = []
    for k in range(10):
        r = 15.0 if k % 2 == 0 else 6.5
        a = math.radians(-90 + 36 * k)
        star.append((sx + r * math.cos(a), sy + r * math.sin(a)))
    art.shape(star, weight=2, fill=Hatch(2.0, 90), name="star")
    art.line([(sx, sy + 6.0), (sx, gy[12])], weight=2, name="stalk")
    return art.build()



# ---- helpers of the three scenes ----------------------------------------------------------
def lobes(cx, cy, rx, ry, n, bump, turn=0.0):
    """A cloud or tree-crown outline: n round lobes about an ellipse, with cusps between them."""
    parts = [Polygon(ellipse(cx, cy, rx, ry))]
    for k in range(n):
        a = math.radians(turn + 360.0 * k / n)
        parts.append(Polygon(circle(cx + rx * math.cos(a), cy + ry * math.sin(a), bump)))
    return unary_union(parts)


def _lines(geom):
    if geom.is_empty:
        return []
    if isinstance(geom, LineString):
        return [geom]
    return [l for g in getattr(geom, "geoms", []) for l in _lines(g)]


def _polys(geom):
    if geom.is_empty:
        return []
    if isinstance(geom, Polygon):
        return [geom]
    return [q for g in getattr(geom, "geoms", []) for q in _polys(g)]


def weave(rows, region, reach, least=2.0):
    """A texture of our own as zigzags: the rows (polylines, in order) cut to `region`,
    each joined to the next along the region's edge, as the engine joins the rows of its
    hatching. The turn between two rows follows the edge, so it runs beside the outline
    there. Pieces of a row shorter than `least` are left out. Returns the zigzags (polylines)."""
    rings = []
    for q in _polys(region):
        rings += [LineString(q.exterior.coords)] + [LineString(i.coords) for i in q.interiors]

    def where(p):
        pt = Point(p)
        for n, ring in enumerate(rings):
            if ring.distance(pt) < 1e-6:
                return n, ring.project(pt)
        return None

    def turn(a, b):
        """The way along the edge from a to b, if both lie on one ring and it is short."""
        if math.hypot(a[0] - b[0], a[1] - b[1]) < 1e-6:      # one row goes straight on into the next
            return [a, b]
        wa, wb = where(a), where(b)
        if wa is None or wb is None or wa[0] != wb[0]:
            return None
        ring, ta, tb = rings[wa[0]], wa[1], wb[1]
        total = ring.length
        d = abs(ta - tb)
        if min(d, total - d) > reach:
            return None
        if d <= total - d:
            return list(substring(ring, ta, tb).coords)
        if ta < tb:     # the short way passes the ring's start
            return list(substring(ring, ta, 0.0).coords) + list(substring(ring, total, tb).coords)[1:]
        return list(substring(ring, ta, total).coords) + list(substring(ring, 0.0, tb).coords)[1:]

    chains, done = [], []
    for row in rows:
        pieces = [list(l.coords) for l in _lines(LineString(row).intersection(region)) if l.length > least]
        # every zigzag goes on with the piece it reaches by the shortest turn; the shortest turns first
        ways = []
        for c, pts in enumerate(chains):
            for i, p in enumerate(pieces):
                for rev in (False, True):
                    t = turn(pts[-1], p[-1] if rev else p[0])
                    if t is not None:
                        ways.append((sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(t[:-1], t[1:])), c, i, rev, t))
        ways.sort(key=lambda w: w[:4])
        grown, used = set(), set()
        for d, c, i, rev, t in ways:
            if c in grown or i in used:
                continue
            grown.add(c)
            used.add(i)
            chains[c] += t[1:-1] + (pieces[i][::-1] if rev else pieces[i])
        done += [pts for c, pts in enumerate(chains) if c not in grown]
        chains = [pts for c, pts in enumerate(chains) if c in grown] + [p for i, p in enumerate(pieces) if i not in used]
    return done + chains


class Scene:
    """An Art (a single stroke) that remembers its opaque shapes, so that a texture of
    our own (rings about a sun, a fan of beams, a sea in perspective) can be laid in the
    part of an area that the shapes in front of it leave visible."""

    def __init__(self, **kw):
        self.art = Art(unicursal=True, **kw)
        self.solid = []          # (polygon, outline weight) of every opaque shape, in the order added
        self.frame = kw.get("frame", 2)

    def shape(self, points, weight=2, fill=None, opaque=True, name=None, edge=None):
        """As Art.shape. `edge`: for a shape without an outline whose edge is drawn as a
        line of that weight (rows of our own keep clear of it as of an outline)."""
        poly = self.art.shape(points, weight=weight, fill=fill, opaque=opaque, name=name)
        if opaque:
            self.solid.append((poly, weight, weight if edge is None else edge))
        return poly

    def line(self, points, weight=1, name=None):
        self.art.line(points, weight=weight, name=name)

    def mark(self):
        """The place in the stack of whatever is added next."""
        return len(self.solid)

    def rows(self, area, at, rows, reach, weight=0, name=None, ink=(), tie=8.0, floating=(), least=2.0):
        """Lay `rows` in `area` (a polygon whose outline has `weight`), which lies at
        the place `at` in the stack: under every shape added since mark() gave `at`.
        `ink`: lines (point lists) that the zigzags may also end on. `floating`: shapes
        that stand in the texture with nothing else to hold them (a star in the sky):
        every zigzag that passes one is joined to it by a short double line, as rows
        that end at an outline touch it."""
        def clear(w):       # as the engine: beyond the outermost pass of a single stroke
            return 0.75 * w + 0.75 if w > 0 else 0.6

        page = Polygon(rect(0, 0, W, H))
        edge = self.frame * 1.5 + 0.75
        region = area.buffer(-clear(weight)).intersection(Polygon(rect(edge, edge, W - 2 * edge, H - 2 * edge)))
        above = self.solid[at:]
        front = unary_union([q for q, w, e in above]) if above else Polygon()
        if above:
            region = region.difference(unary_union([q.buffer(clear(e)) for q, w, e in above]))
        # the lines a zigzag can end on: the frame, the outlines of what stands in front, the area's own outline where it shows
        lined = unary_union([q for q, w, e in above if w > 0]) if any(w > 0 for q, w, e in above) else Polygon()
        on = [page.boundary, lined.boundary.difference(front.buffer(-0.05))] + ([area.boundary.difference(front)] if weight > 0 else [])
        on = unary_union([g for g in on + [LineString(l) for l in ink] if not g.is_empty])
        zs = weave(rows, region, reach, least)
        own = [LineString(z) for z in zs]
        ends = [(i, end) for i in range(len(zs)) for end in (0, -1)]
        to = {}
        for i, end in ends:      # tied to the nearest line, as the engine ties its hatching
            here = Point(zs[i][end])
            q = nearest_points(on, here)[0]
            if q.distance(here) <= tie:
                to[(i, end)] = q
        # a floating shape keeps an even number of ends: with an odd number the stroke
        # would have to pass a whole row twice to come back from it
        for poly in floating:
            mine = [k for k, q in to.items() if poly.boundary.distance(q) < 1e-6]
            if len(mine) % 2:
                del to[max(mine, key=lambda k: to[k].distance(Point(zs[k[0]][k[1]])))]
        for i, end in ends:
            if (i, end) not in to:
                # no outline near: on to the row beside it (a turn like any other in the texture)
                here = Point(zs[i][end])
                near = [nearest_points(l, here)[0] for j, l in enumerate(own) if j != i]
                near = [c for c in near if c.distance(here) <= tie]
                if near:
                    to[(i, end)] = min(near, key=lambda c: c.distance(here))
        for i, z in enumerate(zs):
            if (i, 0) in to:
                z.insert(0, (to[(i, 0)].x, to[(i, 0)].y))
            if (i, -1) in to:
                z.append((to[(i, -1)].x, to[(i, -1)].y))
            self.art.line(z, weight=1, name=name)
        for poly in floating:
            for l in own:
                a, b = nearest_points(poly.boundary, l)
                if 1e-6 < a.distance(b) <= 4.0:
                    self.art.line([(b.x, b.y), (a.x, a.y)], weight=2, name=name)

    def build(self):
        return self.art.build()


def puff(s, cx, cy, r, a0=90.0, pitch=6.5, name="smoke"):
    """A curl of smoke: a disc with a spiral from its edge to its middle."""
    s.shape(circle(cx, cy, r, start=a0), weight=2, name=name)
    turns = max(0.75, (r - 2.0) / pitch)
    s.line(spiral(cx, cy, r, 1.5, turns, a0=a0), weight=2, name=name)


def house(sky_from=51.0, sky_pitch=6.0):
    """A cottage with a tiled roof, smoke curling from its chimney, a tree, a fence and a
    path that winds from the door to the viewer. The sky is rings about the sun.
    `sky_from`, `sky_pitch`: the radius of the first ring and the step between rings;
    they are set where the stroke passes no ring of the sky twice."""
    s = Scene()
    GY = 208.0
    sky = Polygon(rect(0, 0, W, GY))
    sky_at = s.mark()
    # the sun: a star of rays about a disc of rings
    sx, sy = 460.0, 43.0
    star = []
    for k in range(28):
        r = 46.0 if k % 2 == 0 else 22.0
        a = math.radians(360.0 * k / 28)
        star.append((sx + r * math.cos(a), sy + r * math.sin(a)))
    s.shape(star, weight=2, name="sun rays")
    s.shape(circle(sx, sy, 25), weight=2, fill=Contour(5.0), name="sun")
    # hills
    hills = smooth([(0, 186), (70, 166), (150, 184), (240, 170), (330, 186), (420, 164), (519, 184)]) + [(519, GY), (0, GY)]
    s.shape(hills, weight=2, fill=Hatch(4.5, 30), name="hills")
    # the lawn
    lawn = s.shape(rect(0, GY, W, H - GY), weight=2, name="lawn")
    lawn_at = s.mark()
    # smoke, the far curls first
    for cx, cy, r in ((148, 34, 25), (190, 28, 21), (224, 25, 17), (249, 34, 13), (263, 47, 9)):
        puff(s, cx, cy, r)
    # the fence
    def fence(x0, x1):
        top = []
        x = x0
        while x < x1:
            top += [(x, 242), (x + 6, 235), (x + 12, 242)]
            x += 12
        s.shape([(x0, 268)] + top + [(x, 268)], weight=1, name="fence")
        xx = x0 + 12
        while xx < x:
            s.line([(xx, 242), (xx, 268)], weight=2, name="fence board")
            xx += 12
    fence(-9, 215)
    fence(395, 530)
    # the house
    s.shape(rect(259, 60, 22, 60), weight=2, fill=Hatch(2.5, 90), name="chimney")
    s.shape(rect(255, 54, 30, 8), weight=2, name="chimney cap")
    s.shape(rect(215, 150, 180, 114), weight=3, name="wall")
    s.shape([(201, 152), (240, 92), (370, 92), (409, 152)], weight=3, fill=Hatch(5.5, 0, kind="scallop", amp=3.5, length=11, shift=0.5), name="roof")
    s.line([(215, 222), (395, 222)], weight=2, name="sill")
    for wx in (235, 335):
        s.shape(rect(wx, 180, 40, 42), weight=2, fill=Hatch(3.5, 45), name="window")
        s.line([(wx + 20, 180), (wx + 20, 222)], weight=2, name="window bar")
        s.line([(wx, 201), (wx + 40, 201)], weight=2, name="window bar")
    door = [(290, 264), (290, 215)] + arc(305, 215, 15, 15, 180, 360, 10) + [(320, 264)]
    s.shape(door, weight=2, fill=Hatch(2.5, 90), name="door")
    # bushes under the windows
    for bx in (250, 360):
        s.shape(lobes(bx, 254, 21, 12, 7, 9, turn=13), weight=2, fill=Contour(4.5), name="bush")
    # the path
    left = smooth([(290, 264), (289, 275), (300, 288), (338, 302), (384, 322), (402, 352)])
    right = smooth([(320, 264), (324, 273), (350, 283), (420, 296), (480, 316), (512, 352)])
    s.shape(left + right[::-1], weight=2, name="path")
    # the tree
    s.shape([(68, 302), (78, 284), (82, 262), (82, 190), (104, 190), (104, 262), (108, 284), (118, 302)], weight=2, fill=Hatch(2.5, 90), name="trunk")
    s.shape(lobes(93, 140, 50, 52, 9, 19, turn=10), weight=3, fill=Contour(5.0), name="crown")
    # flowers in the grass
    for fx, fy, lean in ((160, 303, -8), (212, 289, 3), (263, 307, 10)):
        stem = smooth([(fx, fy), (fx + lean * 0.3, (fy + H) / 2), (fx + lean, H + 2)])
        s.line(stem, weight=2, name="stem")
        lx, ly = stem[len(stem) * 2 // 3]
        side = 1 if lean >= 0 else -1
        s.shape(smooth([(lx, ly), (lx + side * 9, ly - 11), (lx + side * 21, ly - 13), (lx + side * 13, ly - 2)], closed=True), weight=1, name="leaf")
        for k in range(8):
            s.shape(rotate(ellipse(fx + 12, fy, 8, 5.2), 45.0 * k + 10, origin=(fx, fy)), weight=1, name="petal")
        s.shape(circle(fx, fy, 6.5), weight=1, fill=Hatch(2.0, 45), name="flower")
    # the sky: rings about the sun; the lawn: rows that open towards the viewer
    a0, r0, pitch = 360.0 * 10 / 28, sky_from, sky_pitch          # from the tip of a ray
    turns = [spiral(sx, sy, r0 + pitch * k, r0 + pitch * (k + 1), 1.0, a0=a0) for k in range(85)]
    s.rows(sky, sky_at, turns, reach=30.0, name="sky")
    ys, y = [], GY + 3.4
    while y < H:
        ys.append(y)
        y += 3.2 + 5.0 * (y - GY) / (H - GY)
    def swell(y):       # the rows bend a little, as over a rise, more towards the viewer
        d = 16.0 * ((y - GY) / (H - GY)) ** 1.5
        return [(x, y + d * ((x - 250.0) / 270.0) ** 2) for x in range(-6, 527, 6)]
    s.rows(lawn, lawn_at, [swell(y) for y in ys], reach=30.0, weight=2, name="lawn")
    return s.build()


def cloud(cx, base, w, h):
    """A cumulus: round heads on a level base."""
    heads = [(-0.34, 0.42), (-0.08, 0.72), (0.2, 0.55), (0.4, 0.3)]
    parts = [Polygon(rect(cx - w * 0.42, base - h * 0.3, w * 0.84, h * 0.3, r=h * 0.15))]
    for dx, r in heads:
        parts.append(Polygon(circle(cx + dx * w, base - r * h * 0.62, r * h * 0.62)))
    return unary_union(parts)


def wave_row(y, amp, length, phase, skew=0.55):
    """A row of waves across the sheet: sharp crests and broad troughs (a trochoid)."""
    n = int((W + 4 * length) / max(1.2, length / 18.0))
    pts = []
    for i in range(n + 1):
        u = -2 * length + (W + 4 * length) * i / n
        th = 2 * math.pi * u / length + phase
        pts.append((u - skew * length / (2 * math.pi) * math.sin(th), y - amp * math.cos(th)))
    return pts


def curl(cx, cy, r, pitch):
    """A crest curling over about (cx, cy), to the right. Returns the water's edge over
    it (up its back, over the top and down its front to its lowest point), the air
    inside it (the spiral's first turn) and the spiral going on from the lowest point."""
    turns = (r - 1.5) / pitch
    whole = spiral(cx, cy, r, 1.5, turns, a0=-90.0)
    k = int(len(whole) * 0.5 / turns)
    return arc(cx, cy, r, r, -140, -90, 6) + whole[1:k + 1], whole[:int(len(whole) / turns) + 1], whole[k:]


def curled(s, edge, curls, weight, name):
    """The water under `edge` (a line across the sheet with curl()s in it) as a shape,
    the air in the curls left white and their spirals drawn. Returns the shape, its
    place in the stack and the spirals (for rows laid in the water to end on)."""
    water = s.shape(edge + [(W + 150.0, edge[-1][1]), (W + 150.0, H + 5), (-150.0, H + 5), (-150.0, edge[0][1])], weight=weight, name=name)
    at = s.mark()
    for air, rest in curls:
        s.shape(Polygon(air).buffer(-0.4), weight=0, edge=2, name=name)      # (a little inside the line, which it must not hide)
        s.line(rest, weight=2, name=name)
    return water, at, [rest for air, rest in curls]


def breakers(s, base, length, r, pitch, start, count, weight=3, name="breakers"):
    """A running scroll of waves (the old ornament): each rises from the trough, curls
    over and winds into a spiral."""
    edge, curls = [(-150.0, base)], []
    for n in range(count):
        x0 = start + n * length
        cx, cy = x0 + 0.6 * length, base - r - 2.0
        rise = smooth([edge[-1], (cx - length + 0.9 * r, base), (x0 + 0.08 * length, base + 1), (x0 + 0.3 * length, base - 0.35 * r), (cx - 1.4 * r, cy - 0.15 * r)])
        over, air, rest = curl(cx, cy, r, pitch)
        edge += rise[1:] + over
        curls.append((air, rest))
    return curled(s, edge, curls, weight, name)


def sailboat(sky_from=5.0):
    """A sloop under mainsail and jib on a sea of wave rows, the sun going down behind
    it, clouds, gulls, a far shore, and breakers curling in the foreground.
    `sky_from`: the height of the first rule of the sky."""
    s = Scene()
    HY = 196.0                                  # the horizon
    sky = Polygon(rect(0, 0, W, HY))
    sky_at = s.mark()
    sun = s.shape(circle(424, HY, 60), weight=2, name="sun")
    sun_at = s.mark()
    s.shape(cloud(46, 74, 150, 74), weight=2, fill=Contour(6.0, rings=2), name="cloud")
    s.shape(cloud(444, 68, 140, 62), weight=2, fill=Contour(6.0, rings=2), name="cloud")
    hills = [(-5, HY), (-5, 150)] + smooth([(-5, 150), (34, 144), (84, 160), (142, 178), (196, HY)])
    s.shape(hills, weight=2, fill=Hatch(6.0, -40), name="far hills")
    shore = [(-5, HY), (-5, 172)] + smooth([(-5, 172), (26, 168), (58, 178), (92, 184), (128, HY)])
    s.shape(shore, weight=2, fill=Hatch(3.5, 55), name="shore")
    far = s.shape(rect(-5, HY, W + 10, H - HY + 5), weight=2, name="sea")
    far_at = s.mark()
    # the boat
    s.shape([(175, 246), (183, 219), (238, 219), (249, 246)], weight=2, name="cabin")
    sheer = smooth([(118, 231), (185, 239), (262, 242), (335, 237), (400, 220)])
    hull = sheer + [(372, 272), (350, 298), (160, 298), (126, 270)]
    s.shape(hull, weight=3, fill=Hatch(3.2, 0), name="hull")
    s.shape(sheer + move(sheer, 0, 8)[::-1], weight=1, name="rail")
    leech = smooth([(126, 214), (154, 165), (186, 115), (222, 68), (257, 28)])
    s.shape(leech + [(257, 214)], weight=3, fill=Hatch(14.0, 35), name="mainsail")
    jib = smooth([(267, 40), (336, 128), (396, 220)]) + smooth([(396, 220), (334, 222), (272, 214)])[1:] + smooth([(272, 214), (275, 127), (267, 40)])[1:]
    s.shape(jib, weight=3, fill=Hatch(14.0, -35), name="jib")
    s.shape([(264, 10), (264, 30), (212, 27), (228, 20), (212, 13)], weight=1, fill=Hatch(2.0, 0), name="pennant")
    s.shape(rect(258.5, 30, 7, 212), weight=0, name="mast")        # keeps the sky out of the slit between the sails
    s.line([(262, 8), (262, 244)], weight=4, name="mast")
    # the near water, in front of the hull, with the bow wave curling
    swell = wave_row(281, 4.0, 62.0, 1.0)
    bx, by, br = 387.0, 269.0, 11.0
    over, air, rest = curl(bx, by, br, 5.5)
    left = [q for q in swell if q[0] < bx - 3.6 * br]
    right = [q for q in swell if q[0] > bx + 1.8 * br]
    rise = smooth([left[-1], (bx - 2.4 * br, by + 0.55 * br), (bx - 1.4 * br, by - 0.15 * br)])
    near, near_at, bow = curled(s, left + rise[1:] + over + [(bx + 0.9 * br, 282.0)] + right, [(air, rest)], 1, "near sea")
    # breakers in front, each crest curling over
    front, front_at, curls = breakers(s, 327.0, 104.0, 14.0, 6.0, -62.0, 6)
    # gulls
    for gx, gy, w in ((84, 104, 15), (128, 126, 12), (48, 128, 10), (338, 58, 13)):
        s.line(smooth([(gx - w, gy + 2), (gx - w * 0.55, gy - w * 0.4), (gx, gy), (gx + w * 0.55, gy - w * 0.4), (gx + w, gy + 2)]), weight=2, name="gull")
    # the sun's rings; the sky, ruled closer towards the top; the wave rows, wider towards the viewer
    s.rows(sun, sun_at, [circle(424, HY, r) for r in [5.0 * k for k in range(1, 12)]], reach=20.0, weight=2, name="sun")
    ys, y = [], sky_from
    while y < HY:
        ys.append(y)
        y += 3.3 + 3.3 * y / HY
    s.rows(sky, sky_at, [[(-5, y), (W + 5, y)] for y in ys], reach=30.0, name="sky")
    rows, y, k = [], HY + 3.4, 0
    while y < H:
        gap = 3.3 + 3.7 * (y - HY) / (H - HY)
        rows.append(wave_row(y, 0.3 * gap, 3.6 * gap, 2.3 * k))
        y += gap
        k += 1
    s.rows(far, far_at, rows, reach=40.0, weight=2, name="sea", least=9.0)
    s.rows(near, near_at, rows, reach=40.0, weight=1, name="sea", ink=bow)
    s.rows(front, front_at, rows, reach=40.0, weight=3, name="sea", ink=curls)
    return s.build()


def boulder(s, cx, cy, rx, ry, seed, front, top=None):
    """A block of rock: a lit top face (white unless `top` hatches it) over a darker
    front (hatched `front`), six corners about an ellipse."""
    rng = Rng(seed)
    ring = []
    for a in (200, 250, 300, 345, 50, 130):          # four corners above, two below
        a = math.radians(a + 24.0 * (rng.unit() - 0.5))
        d = 0.86 + 0.26 * rng.unit()
        ring.append((cx + rx * d * math.cos(a), cy + ry * d * math.sin(a)))
    s.shape(ring, weight=2, fill=front, name="rock")
    ridge = [(cx + rx * (0.42 + 0.2 * rng.unit()), cy - ry * (0.3 * rng.unit())), (cx - rx * (0.3 + 0.2 * rng.unit()), cy - ry * (0.05 + 0.3 * rng.unit()))]
    s.shape(ring[:4] + ridge, weight=1, fill=top, name="rock top")


def lighthouse(phase=0.2, chimney=394.0):
    """A striped lighthouse on a headland of rocks at night: its light fans out over the
    sky in rays, two beams sweep across, a keeper's cottage, the moon, and breakers.
    `phase`: where the rays start, in ray spacings; `chimney`: the left edge of the
    cottage chimney. Both are set where the stroke passes no ray of the sky twice."""
    s = Scene()
    lx, ly = 322.0, 74.0                         # the lamp
    HY = 222.0                                   # the horizon
    sky_at = s.mark()
    # the moon and the stars
    moon = s.shape(Polygon(circle(64, 142, 25)).difference(Polygon(circle(76, 133, 22))), weight=2, name="moon")
    for x, y, R in ((150, 118, 9), (236, 158, 8), (118, 190, 8), (30, 196, 7), (252, 30, 8), (428, 34, 9), (484, 58, 7), (462, 176, 8), (206, 92, 7)):
        s.line([(x, y - R), (x, y + R)], weight=2, name="star")
        s.line([(x - R * 0.7, y), (x + R * 0.7, y)], weight=2, name="star")
    # the two beams
    def ray(a, r):
        return (lx + r * math.cos(math.radians(a)), ly + r * math.sin(math.radians(a)))
    for a0, a1 in ((184.5, 199.5), (4.5, 19.5)):
        s.shape([(lx, ly), ray(a0, 600), ray(a1, 600)], weight=2, name="beam")
    # the sea, with breakers running in on the rocks
    sea = s.shape(rect(-5, HY, W + 10, H - HY + 5), weight=2, name="sea")
    sea_at = s.mark()
    surf, surf_at, curls = breakers(s, 300.0, 84.0, 13.0, 6.0, -14.0, 3)
    surf2, surf2_at, curls2 = breakers(s, 340.0, 98.0, 14.0, 6.0, -95.0, 4)
    # the headland
    land = smooth([(160, 300), (186, 278), (220, 264), (252, 258), (330, 256), (420, 256), (470, 261), (524, 263)]) + [(524, 353), (300, 353)] + smooth([(300, 353), (246, 336), (198, 320), (160, 300)])[1:-1]
    s.shape(land, weight=3, fill=Hatch(2.6, -50), name="headland")
    # the keeper's cottage
    s.shape(rect(chimney, 193, 12, 20), weight=1, fill=Hatch(2.2, 90), name="chimney")
    s.shape(rect(376, 226, 64, 34), weight=2, name="cottage")
    s.line([(376, 250), (440, 250)], weight=2, name="cottage sill")
    s.shape([(368, 228), (382, 204), (434, 204), (448, 228)], weight=2, fill=Hatch(3.0, 0), name="cottage roof")
    s.shape(rect(386, 236, 12, 24), weight=2, fill=Hatch(2.6, 90), name="cottage door")
    s.shape(rect(410, 236, 18, 14), weight=2, fill=Hatch(3.0, 45), name="cottage window")
    # the tower: white, with dark bands
    top_y, base_y, top_w, base_w = 106.0, 264.0, 17.0, 29.0
    def half(y):
        return top_w + (base_w - top_w) * (y - top_y) / (base_y - top_y)
    s.shape([(lx - top_w, top_y), (lx + top_w, top_y), (lx + base_w, base_y), (lx - base_w, base_y)], weight=3, name="tower")
    step = (base_y - top_y) / 5.0
    for k in (1, 3):
        y0, y1 = top_y + k * step, top_y + (k + 1) * step
        s.shape([(lx - half(y0), y0), (lx + half(y0), y0), (lx + half(y1), y1), (lx - half(y1), y1)], weight=0, fill=Hatch(2.2, 0), opaque=False, name="band")
        for y in (y0, y1):
            s.line([(lx - half(y), y), (lx + half(y), y)], weight=2, name="band edge")
    for k in (0, 2):
        y1 = top_y + (k + 1) * step
        s.shape([(lx - 4.5, y1 + 2), (lx - 4.5, y1 - 10)] + arc(lx, y1 - 10, 4.5, 4.5, 180, 360, 6) + [(lx + 4.5, y1 + 2)], weight=1, fill=Hatch(2.0, 90), name="tower window")
    s.shape([(lx - 8, base_y), (lx - 8, base_y - 18)] + arc(lx, base_y - 18, 8, 8, 180, 360, 8) + [(lx + 8, base_y)], weight=2, fill=Hatch(2.6, 90), name="tower door")
    # the lantern: lamp room, gallery and dome
    s.shape(rect(lx - 13, ly - 16, 26, 32), weight=2, name="lamp room")
    for dx in (-4.4, 4.4):
        s.line([(lx + dx, ly - 16), (lx + dx, ly + 12)], weight=2, name="glazing bar")
    s.shape(rect(lx - 24, ly + 12, 48, 14), weight=2, fill=Hatch(5.0, 90), name="gallery rail")
    s.shape(rect(lx - 28, ly + 26, 56, 6), weight=2, name="gallery")
    s.shape(arc(lx, ly - 16, 19, 18, 180, 360, 16), weight=2, fill=Hatch(2.6, 0), name="dome")
    s.line([(lx, ly - 34), (lx, ly - 46)], weight=2, name="finial")
    # the rocks in front: three rows of blocks, lit from above (white tops, dark fronts)
    dark, mid = Hatch(2.8, 62), Hatch(3.6, -58)
    blocks = ((210, 282, 28, 20), (262, 272, 38, 24), (334, 280, 30, 20), (392, 272, 40, 25), (456, 274, 32, 21), (510, 270, 34, 24),
              (236, 312, 40, 25), (300, 304, 34, 22), (364, 310, 44, 27), (434, 304, 36, 24), (498, 310, 42, 27),
              (292, 342, 46, 26), (368, 344, 38, 24), (440, 340, 48, 28), (514, 344, 40, 26))
    for i, (cx, cy, rx, ry) in enumerate(blocks):
        boulder(s, cx, cy, rx, ry, 977 + 31 * i, (dark, mid)[i % 2])
    # the light: rays about the lamp, in rings that double their number
    page = Polygon(rect(0, 0, W, H))
    lamp = Point(lx, ly)
    for r0, r1, da in ((30.0, 51.0, 8.4), (56.0, 103.0, 4.2), (108.0, 207.0, 2.1), (212.0, 700.0, 1.05)):
        ring = lamp.buffer(r1, 64).difference(lamp.buffer(r0, 64)).intersection(page)
        rays = [[ray(90.0 + da * (j + phase), r0 - 3), ray(90.0 + da * (j + phase), r1 + 3)] for j in range(int(round(360.0 / da)))]
        s.rows(ring, sky_at, rays, reach=60.0, name="night", tie=12.0, floating=[moon])
    # the wave rows
    rows, y, k = [], HY + 3.4, 0
    while y < H:
        gap = 3.3 + 3.7 * (y - HY) / (H - HY)
        rows.append(wave_row(y, 0.3 * gap, 3.6 * gap, 2.3 * k))
        y += gap
        k += 1
    s.rows(sea, sea_at, rows, reach=40.0, weight=2, name="sea", least=9.0)
    s.rows(surf, surf_at, rows, reach=40.0, weight=3, name="sea", ink=curls, least=9.0)
    s.rows(surf2, surf2_at, rows, reach=40.0, weight=3, name="sea", ink=curls2, least=9.0)
    return s.build()


PICTURES = [
    ("house", "House", "A cottage, a tree and a winding path, in one line.", house),
    ("maze", "Maze", "A maze drawn as one line: in at the corner, find the star.", maze),
    ("sailboat", "Sailboat", "A sloop on a sea of waves under the sun, in one line.", sailboat),
    ("lighthouse", "Lighthouse", "A lighthouse on rocks, its beams across the night sky.", lighthouse),
]
