"""Engine of the gallery's own line art (SOT-GAL-008, REQ-CHAT-20261206-006).

An Etch A Sketch draws one line and cannot lift its stylus, so a picture made for it
is one continuous route. A picture is described here the way a flat illustration is:

    art = Art()
    art.shape(points, weight=2, fill=Hatch(2.0))     # a closed outline, hatched inside
    art.line(points, weight=1)                       # a line
    route = art.build()                              # ONE polyline, from the corner

* Coordinates are the drawing units of the area inside the machine's margin:
  519 x 348 (3:2), x to the right, y down, 1 unit = 0.256 mm; the stylus line is
  about 1.6 units wide.
* Shapes are opaque and stacked like paper cut-outs: a later shape hides what is
  under it (outlines, lines and hatching are cut there), so a scene is composed
  back to front. `opaque=False` draws a shape over what is below without hiding it.
* `weight` is the number of passes of an outline or line: passes run side by side
  PITCH units apart, so weight 2 or 3 is a bold line with a stylus of one width.
* `fill` is hatching: rows `spacing` units apart at `angle`, straight, wavy,
  scalloped or stepped, joined at their ends into zigzags (so a fill is itself a
  continuous line), or `Contour` rings. About 2 units apart reads as solid black.
* A frame is drawn on the edge of the area, and the route starts at its top left
  corner, where the stylus enters the area (the device's "way in" has no length).

build() makes the route:

1. hidden parts are removed, the hatching is made, and every zigzag is tied to the
   nearest line at both ends;
2. the lines become a graph: cut where they cross and where one ends on another;
   it must be connected, or build() fails and names what is loose (a picture whose
   parts no ink connects would need a line across blank paper, SOT-DRAW-002);
3. the route is a postman tour: where it cannot go on without passing a line a
   second time, the cheapest way along the lines is taken again. `unicursal=False`
   draws that second time exactly over the first (going back over ink already
   drawn). `unicursal=True` draws it as one more pass beside the others, so the
   line never goes back over itself: the picture is a single stroke by
   construction (the set One-line classics);
4. the tour is walked from the corner (Hierholzer) and written as one polyline.

Things to know when drawing with it (found while the sixteen were drawn):

* Everything must hang together by ink. A part lying on a white (unfilled) shape, or a
  hole in one, touches nothing: tie it in by design (a string, a ground line, a part
  that crosses the edge). Hatching ties in what lies on it; `Contour` rings do not.
* The rows of a hatch are joined at their ends into zigzags only where the jog runs
  along the region's edge (a short jog, or a longer one within HUG of the edge);
  elsewhere each row ends on the outline, so no stray line crosses the rows. Each end
  of a zigzag is tied to the nearest line within TIE of its ink: a patch without an
  outline (`weight=0`) must end on other lines.
* The device rounds points to whole units and simplifies by half a unit: a solid fill
  (spacing 2) comes out solid with level or upright rows and scratchy at other angles,
  and a long level line may come out a unit askew. Fit spacing and phase of a solid
  fill to its edges, or a sliver of white stays beside the outline.
* An end joins another line only within SNAP of its centre line, not of its ink.
* The drawing time follows the number of movements as well as the length: the same
  tone from separate lines costs more minutes than from one zigzag.

Needs numpy, scipy and shapely (a PC tool; the device reads only the SVG it writes).
"""
import math

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components, dijkstra
from scipy.spatial import cKDTree
from shapely import affinity
from shapely.geometry import GeometryCollection, LineString, MultiLineString, MultiPolygon, Point, Polygon, box
from shapely.ops import nearest_points, unary_union
from shapely.prepared import prep
from shapely.strtree import STRtree

from .engine_check import revisited  # noqa: F401  (used by make_line_art.py)

W, H = 519.0, 348.0      # the area inside the margin (559 x 388 units, margin 20)
LINE = 1.6               # stylus line width, drawing units
PITCH = 1.5              # distance between the passes of a bold line
SOLID = 2.0              # hatch spacing that reads as black
MAX_SHAPE = 400          # points per <path>: the device holds 1,024 of one shape
SNAP = 0.6               # an end this near another line ends on it
TIE = 6.0                # a row of hatching ends on the nearest line within this of its ink
HUG = 1.0                # a long jog between two rows of hatching stays this near the region's edge
CLEAR = 0.75             # hatching stays this far from the outermost pass of an outline
CONTACT = 1.2            # a row of hatching that ends this near an outline's outermost pass touches it (their inks meet)


class ArtError(Exception):
    pass


# ---- shapes -------------------------------------------------------------------------
def arc(cx, cy, rx, ry=None, a0=0.0, a1=360.0, n=None):
    """Points of an elliptical arc, angles in degrees, clockwise on the screen from +x."""
    ry = rx if ry is None else ry
    if n is None:
        n = max(4, int(abs(a1 - a0) / 360.0 * max(16, 2.2 * math.pi * max(rx, ry) / 2.5)))
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def circle(cx, cy, r, n=None, start=0.0):
    return arc(cx, cy, r, r, start, start + 360.0, n)


def ellipse(cx, cy, rx, ry, n=None, start=0.0):
    return arc(cx, cy, rx, ry, start, start + 360.0, n)


def rect(x, y, w, h, r=0.0):
    """A rectangle (closed), with corners of radius r."""
    if r <= 0:
        return [(x, y), (x + w, y), (x + w, y + h), (x, y + h), (x, y)]
    r = min(r, w / 2, h / 2)
    out = []
    out += arc(x + w - r, y + r, r, r, -90, 0, 5)
    out += arc(x + w - r, y + h - r, r, r, 0, 90, 5)
    out += arc(x + r, y + h - r, r, r, 90, 180, 5)
    out += arc(x + r, y + r, r, r, 180, 270, 5)
    out.append(out[0])
    return out


def bezier(p0, p1, p2, p3, n=16):
    out = []
    for i in range(n + 1):
        t = i / n
        a, b, c, d = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        out.append((a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]))
    return out


def smooth(points, closed=False, step=3.0):
    """A smooth curve through the points (Catmull-Rom), a point about every `step` units."""
    p = [tuple(map(float, q)) for q in points]
    if len(p) < 3:
        return p
    if closed:
        if p[0] == p[-1]:
            p = p[:-1]
        ext = [p[-1]] + p + [p[0], p[1]]
        count = len(p)
    else:
        ext = [p[0]] + p + [p[-1]]
        count = len(p) - 1
    out = []
    for i in range(count):
        p0, p1, p2, p3 = ext[i], ext[i + 1], ext[i + 2], ext[i + 3]
        n = max(2, int(math.hypot(p2[0] - p1[0], p2[1] - p1[1]) / step))
        for j in range(n):
            t = j / n
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p1[k]) + (-p0[k] + p2[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t2 +
                                    (-p0[k] + 3 * p1[k] - 3 * p2[k] + p3[k]) * t3) for k in (0, 1)))
    out.append(out[0] if closed else p[-1])
    return out


def spiral(cx, cy, r0, r1, turns, a0=0.0, clockwise=True):
    """From radius r0 to r1 in `turns` turns, starting at angle a0 (degrees)."""
    n = max(8, int(turns * 2 * math.pi * max(r0, r1) / 2.5))
    out = []
    for i in range(n + 1):
        t = i / n
        a = math.radians(a0) + (1 if clockwise else -1) * 2 * math.pi * turns * t
        r = r0 + (r1 - r0) * t
        out.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return out


def move(points, dx=0.0, dy=0.0):
    return [(x + dx, y + dy) for x, y in points]


def scale(points, sx, sy=None, origin=(0.0, 0.0)):
    sy = sx if sy is None else sy
    return [(origin[0] + (x - origin[0]) * sx, origin[1] + (y - origin[1]) * sy) for x, y in points]


def rotate(points, degrees, origin=(0.0, 0.0)):
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return [(origin[0] + (x - origin[0]) * c - (y - origin[1]) * s, origin[1] + (x - origin[0]) * s + (y - origin[1]) * c) for x, y in points]


def mirror(points, x0):
    """Mirrored left to right about the vertical line x = x0."""
    return [(2 * x0 - x, y) for x, y in points]


def close(points):
    p = list(points)
    return p if p[0] == p[-1] else p + [p[0]]


def polylen(p):
    p = np.asarray(p, float)
    return float(np.hypot(*np.diff(p, axis=0).T).sum()) if len(p) > 1 else 0.0


# ---- hatching -----------------------------------------------------------------------
class Hatch:
    """Rows `spacing` apart at `angle` degrees (0: level), joined into zigzags.

    kind: 'straight'; 'wave' (a sine of height `amp` and length `length`); 'scallop'
    (arches, points down for amp > 0: roof tiles, up for amp < 0: waves); 'step' (a
    square wave: brickwork when every other row is shifted, `shift` = 0.5).
    inset: how far the rows stay from the shape's edge (default: just inside its outline)."""

    def __init__(self, spacing=SOLID, angle=0.0, kind="straight", amp=0.0, length=20.0, shift=0.0, inset=None, phase=0.0):
        self.spacing, self.angle, self.kind, self.amp, self.length = float(spacing), float(angle), kind, float(amp), float(length)
        self.shift, self.inset, self.phase = float(shift), inset, float(phase)

    def row(self, x0, x1, k, y):
        """The row's points from x0 to x1 in the hatch's own (turned) frame."""
        if self.kind == "straight" or self.amp == 0:
            return [(x0, y), (x1, y)]
        Lw = self.length
        off = self.shift * Lw * (k % 2)
        if self.kind == "step":
            pts = []
            j = math.floor((x0 - off) / Lw)
            x = off + j * Lw
            while x < x1 + Lw:
                hi = (j % 2) == 0
                yy = y + (self.amp if hi else 0.0)
                pts += [(x, yy), (x + Lw, yy)]
                x += Lw
                j += 1
            return pts
        n = max(2, int((x1 - x0) / 1.5))
        pts = []
        for i in range(n + 1):
            x = x0 + (x1 - x0) * i / n
            u = (x - off) / Lw
            if self.kind == "wave":
                pts.append((x, y + self.amp * math.sin(2 * math.pi * u)))
            else:   # scallop
                pts.append((x, y + self.amp * abs(math.sin(math.pi * u))))
        if self.kind == "scallop":   # the cusps exactly
            j0, j1 = math.ceil((x0 - off) / Lw), math.floor((x1 - off) / Lw)
            pts += [(off + j * Lw, y) for j in range(j0, j1 + 1)]
            pts.sort()
        return pts


class Contour:
    """Rings `spacing` apart following the shape's edge inwards, joined by short links."""

    def __init__(self, spacing=4.0, inset=None, rings=None):
        self.spacing, self.inset, self.rings = float(spacing), inset, rings


def _lines_of(geom):
    """The LineStrings of a geometry, in order."""
    if geom is None or geom.is_empty:
        return []
    if isinstance(geom, LineString):
        return [geom] if len(geom.coords) >= 2 else []
    if isinstance(geom, (MultiLineString, GeometryCollection)):
        out = []
        for g in geom.geoms:
            out += _lines_of(g)
        return out
    if hasattr(geom, "boundary") and not isinstance(geom, Point):
        return _lines_of(geom.boundary)
    return []


def _polys_of(geom):
    if geom is None or geom.is_empty:
        return []
    if isinstance(geom, Polygon):
        return [geom]
    if isinstance(geom, (MultiPolygon, GeometryCollection)):
        out = []
        for g in geom.geoms:
            out += _polys_of(g)
        return out
    return []


def _merge_runs(lines):
    """Pieces that continue one another (a ring cut where it starts) joined again."""
    lines = [list(l.coords) for l in lines]
    changed = True
    while changed and len(lines) > 1:
        changed = False
        for i in range(len(lines)):
            for j in range(len(lines)):
                if i == j:
                    continue
                a, b = lines[i], lines[j]
                if math.hypot(a[-1][0] - b[0][0], a[-1][1] - b[0][1]) < 1e-7:
                    lines[i] = a + b[1:]
                    del lines[j]
                    changed = True
                    break
            if changed:
                break
    return lines


def zigzags(region, hatch):
    """The hatch rows inside `region` (already inset), joined into zigzag polylines."""
    out = []
    for part in _polys_of(region):
        if part.area < hatch.spacing * hatch.spacing:
            continue
        R = affinity.rotate(part, -hatch.angle, origin=(0, 0))
        near = prep(R.buffer(0.35))
        edge = prep(R.boundary.buffer(HUG))
        short = 1.6 * hatch.spacing + 2.0 * abs(hatch.amp) + 1.0
        minx, miny, maxx, maxy = R.bounds
        extra = abs(hatch.amp) + 1.0
        k0 = math.floor((miny - extra - hatch.phase) / hatch.spacing)
        k1 = math.ceil((maxy + extra - hatch.phase) / hatch.spacing)
        chains = []      # [points, last piece, pen at the piece's 'a' (first) or 'b' (last) end, row]
        done = []
        for k in range(k0, k1 + 1):
            y = k * hatch.spacing + hatch.phase
            row = hatch.row(minx - 2.0, maxx + 2.0, k, y)
            pieces = [list(l.coords) for l in _lines_of(LineString(row).intersection(R)) if l.length > 0.4]
            for p in pieces:
                if p[0][0] > p[-1][0]:
                    p.reverse()
            pieces.sort(key=lambda p: p[0][0])
            used = [False] * len(pieces)
            still = []
            for ch in chains:
                pts, last, row_k = ch
                pen = pts[-1]
                best, bi, brev = None, -1, False
                for i, p in enumerate(pieces):
                    if used[i] or p[-1][0] < last[0] - 1e-6 or p[0][0] > last[1] + 1e-6:
                        continue
                    for rev in (False, True):
                        q = p[-1] if rev else p[0]
                        d = math.hypot(q[0] - pen[0], q[1] - pen[1])
                        if d > 4.0 * hatch.spacing + 2.0 * abs(hatch.amp) + 2.0:
                            continue
                        if best is None or d < best:
                            jog = LineString([pen, q])
                            # from one row to the next along the region's edge: a longer jog
                            # must follow the edge, or it would be a stray line across the rows
                            if d < 1e-6 or (near.contains(jog) and (d <= short or edge.contains(jog))):
                                best, bi, brev = d, i, rev
                if bi < 0:
                    done.append(pts)
                    continue
                p = pieces[bi]
                used[bi] = True
                pts += (p[::-1] if brev else p)
                still.append([pts, (p[0][0], p[-1][0]), k])
            chains = still
            for i, p in enumerate(pieces):
                if not used[i]:
                    chains.append([list(p), (p[0][0], p[-1][0]), k])
        done += [ch[0] for ch in chains]
        for pts in done:
            if polylen(pts) < 0.5:
                continue
            ls = affinity.rotate(LineString(pts), hatch.angle, origin=(0, 0))
            out.append(list(ls.coords))
    return out


def contours(region, spec, outer):
    """Rings following the edge of `region` inwards. Each ring is a closed line; a short
    link joins it to the ring outside it (the first one to `outer`, the shape's own edge)."""
    out = []

    def walk(poly, depth, entry):
        if poly.is_empty or poly.area < spec.spacing * spec.spacing or (spec.rings is not None and depth >= spec.rings):
            return
        ring = list(poly.exterior.coords)[:-1]
        i = int(np.argmin([math.hypot(x - entry[0], y - entry[1]) for x, y in ring]))
        ring = ring[i:] + ring[:i + 1]
        if math.hypot(ring[0][0] - entry[0], ring[0][1] - entry[1]) > 1e-6:
            out.append([entry, ring[0]])
        out.append(ring)
        for child in _polys_of(poly.buffer(-spec.spacing)):
            if child.area < spec.spacing * spec.spacing:
                continue
            j = int(np.argmin([Point(x, y).distance(child.exterior) for x, y in ring]))
            walk(child, depth + 1, ring[j])

    for part in _polys_of(region):
        if part.is_empty:
            continue
        first = part.exterior.coords[0]
        q = outer.interpolate(outer.project(Point(first))) if outer is not None and not outer.is_empty else Point(first)
        walk(part, 0, (q.x, q.y))
    return out


# ---- the picture --------------------------------------------------------------------
class Art:
    def __init__(self, unicursal=False, frame=2, gap=None):
        """frame: passes of the frame on the edge of the area (they run inwards from it);
        gap: (x0, x1), an opening in the frame's top side (a maze's way in)."""
        self.unicursal = unicursal
        self.frame_weight = frame
        self.gap = gap
        self.items = []
        self.stats = {}

    def shape(self, points, weight=2, fill=None, opaque=True, holes=None, name=None):
        """A closed shape; `fill`: a Hatch, a Contour or a list of them."""
        poly = points if isinstance(points, (Polygon, MultiPolygon)) else Polygon(points, holes or [])
        if not poly.is_valid:
            poly = poly.buffer(0)
        fills = [] if fill is None else (list(fill) if isinstance(fill, (list, tuple)) else [fill])
        self.items.append(("shape", poly, weight, fills, opaque, name))
        return poly

    def line(self, points, weight=1, name=None):
        pts = [tuple(map(float, p)) for p in points]
        if len(pts) >= 2:
            self.items.append(("line", LineString(pts), weight, None, False, name))

    # -- 1. what is visible, and the hatching --
    def _strokes(self):
        page = box(0.0, 0.0, W, H)
        edge = page.boundary.buffer(0.05)
        strokes = []     # [coords, weight, kind, name]
        fills = []       # (region, hatch, outline weight, name)
        cover = hide = None     # everything opaque above the item being placed
        drawn = []              # outlines already placed (of shapes above): not drawn twice
        for kind, geom, weight, fl, opaque, name in reversed(self.items):
            if kind == "line":
                vis = geom.intersection(page)
                if hide is not None:
                    vis = vis.difference(hide)
                for l in _merge_runs(_lines_of(vis)):
                    if polylen(l) > 0.3:
                        strokes.append([l, weight, "line", name])
                continue
            poly = geom.intersection(page)
            if poly.is_empty:
                continue
            region = poly if cover is None else poly.difference(cover)
            if weight > 0:
                vis = poly.boundary.difference(edge)
                if hide is not None:
                    vis = vis.difference(hide)
                same = [d for d in drawn if d.intersects(vis)]
                if same:
                    vis = vis.difference(unary_union(same).buffer(0.05))
                for l in _merge_runs(_lines_of(vis)):
                    if polylen(l) > 0.3:
                        strokes.append([l, weight, "outline", name])
                        drawn.append(LineString(l))
            for h in fl:
                fills.append((region, h, weight, name, poly))
            if opaque:
                cover = poly if cover is None else unary_union([cover, poly])
                hide = cover.buffer(0.05)
        strokes.reverse()
        # the frame: from the top left corner, where the route starts, clockwise on the screen
        if self.gap:
            x0, x1 = self.gap
            frame = [(x1, 0.0), (W, 0.0), (W, H), (0.0, H), (0.0, 0.0)] + ([(x0, 0.0)] if x0 > 0 else [])
        else:
            frame = [(0.0, 0.0), (W, 0.0), (W, H), (0.0, H), (0.0, 0.0)]
        strokes.insert(0, [frame, self.frame_weight, "frame", "frame"])
        # Hatching stays clear of the outlines at its region's edge by CLEAR beyond their
        # outermost pass: its rows end where their ink meets the outline's, and the
        # turns between rows never run along a pass of the outline.
        # (A single stroke may pass an outline once more than its weight, beside the
        # other passes: room is left for that pass.)
        def half(s):
            n = s[1] - 1 + (1 if self.unicursal else 0)
            return n * PITCH if s[2] == "frame" else n / 2.0 * PITCH

        self._half = [half(s) for s in strokes]
        outl = [(LineString(s[0]), half(s)) for s in strokes if s[2] in ("outline", "frame")]
        otree = STRtree([o[0] for o in outl])
        hatch = []
        for region, h, weight, name, poly in reversed(fills):
            if region.is_empty:
                continue
            if h.inset is not None:
                inner = region.buffer(-h.inset)
            else:
                zone = region.boundary.buffer(0.3)
                inner = region.buffer(-0.6)
                clear = []
                for i in otree.query(zone):
                    l, hw = outl[int(i)]
                    part = l.intersection(zone)
                    if not part.is_empty:
                        clear.append(part.buffer(hw + CLEAR))
                if clear:
                    inner = inner.difference(unary_union(clear))
            if isinstance(h, Contour):
                for c in contours(inner, h, region.boundary):
                    strokes.append([c, 1, "line", name])
            else:
                for z in zigzags(inner, h):
                    hatch.append([z, 1, "hatch", name])
        self._half = [half(s) for s in strokes]
        return strokes, hatch

    # -- 2. the graph --
    def _graph(self, strokes, hatch):
        lines = [LineString(s[0]) for s in strokes]
        tree = STRtree(lines)
        cuts = [[] for _ in strokes]     # stroke -> points where it is cut
        cuts[0].append((0.0, 0.0))       # the corner is a node of the frame

        widest = max(self._half) if self._half else 0.0

        def near(pt, me, limit, ink=False):
            """(distance, stroke, nearest point) of every other stroke within `limit` of
            its line (`ink`: of the outermost pass of a bold one)."""
            p = Point(pt)
            out = []
            for j in tree.query(p.buffer(limit + 0.7 + (widest if ink else 0.0))):
                j = int(j)
                if j == me:
                    continue
                d = lines[j].distance(p)
                if d <= limit + (self._half[j] if ink else 0.0):
                    q = lines[j].interpolate(lines[j].project(p))
                    out.append((d, j, (q.x, q.y)))
            return sorted(out)

        # an end that lies on another line ends exactly on it
        for i, s in enumerate(strokes):
            c = s[0]
            if math.hypot(c[0][0] - c[-1][0], c[0][1] - c[-1][1]) < 1e-9:
                continue
            for end in (0, -1):
                found = near(c[end], i, SNAP)
                if found:
                    c[end] = found[0][2]
                    for d, j, q in near(c[end], i, 0.01):
                        cuts[j].append(c[end])
            lines[i] = LineString(c)
        tree = STRtree(lines)
        # crossings
        for i in range(len(lines)):
            for j in tree.query(lines[i]):
                j = int(j)
                if j <= i:
                    continue
                x = lines[i].intersection(lines[j])
                if x.is_empty:
                    continue
                for g in (x.geoms if hasattr(x, "geoms") else [x]):
                    pts = [(g.x, g.y)] if isinstance(g, Point) else ([g.coords[0], g.coords[-1]] if isinstance(g, LineString) and len(g.coords) >= 2 else [])
                    for p in pts:
                        cuts[i].append(p)
                        cuts[j].append(p)
        # every zigzag is tied to the nearest line at both ends
        for z in hatch:
            c = z[0]
            for end in (0, -1):
                found = near(c[end], -1, TIE, ink=True)
                if not found:
                    raise ArtError(f"hatching of {z[3]!r} ends at {c[end][0]:.0f},{c[end][1]:.0f} with no line within {TIE:.0f} units: give the shape an outline")
                d, j, q = found[0]
                if d > 1e-6:
                    if end == 0:
                        c.insert(0, q)
                    else:
                        c.append(q)
                cuts[j].append(q)
        hlines = [LineString(z[0]) for z in hatch]
        hcuts = [[] for _ in hatch]
        links = []      # short lines from a row of hatching to the outline it ends at

        def pieces(coords, line, where, tag):
            """`coords` cut at the points `where`; each piece is [coords, weight, kind, name]."""
            total = line.length
            ts = sorted((line.project(Point(q)), q) for q in where)
            ts = [(t, q) for t, q in ts if 1e-4 < t < total - 1e-4]
            if not ts:
                return [[coords] + tag]
            arr = np.asarray(coords, float)
            cum = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(arr, axis=0).T))])
            out = []
            piece = [coords[0]]
            vi = 1
            last_t = -1.0
            for t, q in ts:
                if t - last_t < 1e-3:
                    continue
                while vi < len(coords) and cum[vi] < t - 1e-6:
                    piece.append(coords[vi])
                    vi += 1
                piece.append(q)
                out.append([piece] + tag)
                piece = [q]
                while vi < len(coords) and cum[vi] <= t + 1e-6:
                    vi += 1
                last_t = t
            piece += coords[vi:]
            if len(piece) >= 2:
                out.append([piece] + tag)
            return out

        for attempt in range(40):
            edges, owner = [], []      # owner: ('s', stroke) or ('h', zigzag) or ('l', link)
            for i, s in enumerate(strokes):
                for e in pieces(s[0], lines[i], cuts[i], [s[1], s[2], s[3]]):
                    edges.append(e)
                    owner.append(("s", i))
            for i, z in enumerate(hatch):
                for e in pieces(z[0], hlines[i], hcuts[i], [1, "hatch", z[3]]):
                    edges.append(e)
                    owner.append(("h", i))
            for k, l in enumerate(links):
                edges.append(l)
                owner.append(("l", k))
            keep = [k for k, e in enumerate(edges) if polylen(e[0]) > 1e-6]
            edges = [edges[k] for k in keep]
            owner = [owner[k] for k in keep]
            ends = np.array([p for e in edges for p in (e[0][0], e[0][-1])], float)
            parent = list(range(len(ends)))

            def find(a):
                while parent[a] != a:
                    parent[a] = parent[parent[a]]
                    a = parent[a]
                return a

            for a, b in cKDTree(ends).query_pairs(r=0.02):
                ra, rb = find(a), find(b)
                if ra != rb:
                    parent[rb] = ra
            roots = sorted({find(i) for i in range(len(ends))})
            index = {r: n for n, r in enumerate(roots)}
            node_of = [index[find(i)] for i in range(len(ends))]
            pos = np.zeros((len(roots), 2))
            cnt = np.zeros(len(roots))
            for i, n in enumerate(node_of):
                pos[n] += ends[i]
                cnt[n] += 1
            pos /= cnt[:, None]
            E = [(node_of[2 * k], node_of[2 * k + 1], e) for k, e in enumerate(edges)]
            N = len(pos)
            ncomp, comp = connected_components(coo_matrix((np.ones(len(E)), ([e[0] for e in E], [e[1] for e in E])), shape=(N, N)), directed=False)
            if ncomp == 1:
                break
            # Parts that only hatching reaches: a row of hatching that ends at an outline
            # (or crosses a line) touches it, so it is joined to it there by a link no
            # longer than CONTACT. The fewest such links, the shortest first.
            scomp, hcomp = {}, {}
            for k, (kind, i) in enumerate(owner):
                (scomp if kind == "s" else hcomp if kind == "h" else {}).setdefault(i, comp[E[k][0]])
            cands = []
            for h, hl in enumerate(hlines):
                if h not in hcomp:
                    continue
                for j in tree.query(hl.buffer(CONTACT + 6.0)):
                    j = int(j)
                    if j not in scomp or scomp[j] == hcomp[h]:
                        continue
                    x = hl.intersection(lines[j])
                    if not x.is_empty:
                        g = x.geoms[0] if hasattr(x, "geoms") else x
                        p = g.coords[0]
                        cands.append((0.0, h, j, (p[0], p[1]), (p[0], p[1])))
                        continue
                    d = hl.distance(lines[j])
                    if d <= CONTACT + self._half[j]:
                        a, b = nearest_points(hl, lines[j])
                        cands.append((d, h, j, (a.x, a.y), (b.x, b.y)))
            cands.sort()
            group = list(range(ncomp))

            def gfind(a):
                while group[a] != a:
                    group[a] = group[group[a]]
                    a = group[a]
                return a

            added = 0
            for d, h, j, p, q in cands:
                ga, gb = gfind(hcomp[h]), gfind(scomp[j])
                if ga == gb:
                    continue
                group[gb] = ga
                hcuts[h].append(p)
                cuts[j].append(q)
                if d > 1e-6:
                    links.append([[p, q], 1, "link", hatch[h][3]])
                added += 1
            if not added:
                break
        self._links = len(links)
        return pos, E

    # -- 3. and 4. the tour --
    def build(self):
        strokes, hatch = self._strokes()
        pos, E = self._graph(strokes, hatch)
        N = len(pos)
        ii = [e[0] for e in E]
        jj = [e[1] for e in E]
        ncomp, comp = connected_components(coo_matrix((np.ones(len(E)), (ii, jj)), shape=(N, N)), directed=False)
        start = int(np.argmin(np.hypot(pos[:, 0], pos[:, 1])))
        if math.hypot(pos[start][0], pos[start][1]) > 0.05:
            raise ArtError("no line at the corner")
        if ncomp > 1:
            loose = {}
            for u, v, e in E:
                if comp[u] != comp[start]:
                    loose.setdefault(comp[u], []).append(e)
            msg = []
            for c, es in list(loose.items())[:12]:
                e = max(es, key=lambda e: polylen(e[0]))
                x, y = e[0][0]
                msg.append(f"{e[3] or e[2]} near {x:.0f},{y:.0f} ({len(es)} pieces)")
            raise ArtError(f"{ncomp - 1} part(s) not connected to the rest by any line: " + "; ".join(msg))
        length = np.array([polylen(e[2][0]) for e in E])
        # going again along hatching would spoil it: dear
        cost = np.array([length[k] * (6.0 if e[2][2] == "hatch" else 1.0) + 0.01 for k, e in enumerate(E)])
        mult = [e[2][1] for e in E]
        deg = np.zeros(N, int)
        for k, (u, v, e) in enumerate(E):
            deg[u] += mult[k]
            deg[v] += mult[k]
        odd = set(np.nonzero(deg % 2)[0].tolist())
        odd ^= {start}             # the route starts at the corner and may end anywhere
        odd = np.array(sorted(odd), int)
        best = {}
        for k, (u, v, e) in enumerate(E):
            if u == v:
                continue
            key = (min(u, v), max(u, v))
            if key not in best or cost[k] < cost[best[key]]:
                best[key] = k
        extra = [0] * len(E)
        end_node = start
        if len(odd) > 1:
            gi = [k[0] for k in best] + [k[1] for k in best]
            gj = [k[1] for k in best] + [k[0] for k in best]
            gw = [cost[v] for v in best.values()] * 2
            G = coo_matrix((gw, (gi, gj)), shape=(N, N)).tocsr()
            D, pred = dijkstra(G, indices=odd, return_predecessors=True)
            Dm = D[:, odd].copy()
            n = len(odd)
            np.fill_diagonal(Dm, np.inf)
            # greedy pairs, cheapest first; one is left over: where the route ends
            order = np.dstack(np.unravel_index(np.argsort(Dm, axis=None), Dm.shape))[0]
            mate = -np.ones(n, int)
            left = n
            for a, b in order:
                if left <= 1:
                    break
                if mate[a] < 0 and mate[b] < 0 and a != b:
                    mate[a], mate[b] = b, a
                    left -= 2
            pairs = [(a, mate[a]) for a in range(n) if mate[a] > a]
            free = [a for a in range(n) if mate[a] < 0]
            # improve: exchange partners of two pairs, or move the free end
            for _ in range(12 if len(pairs) < 1500 else 0):
                better = False
                for x in range(len(pairs)):
                    a, b = pairs[x]
                    for y in range(x + 1, len(pairs)):
                        c, d = pairs[y]
                        now = Dm[a, b] + Dm[c, d]
                        if Dm[a, c] + Dm[b, d] < now - 1e-9:
                            pairs[x], pairs[y] = (a, c), (b, d)
                            a, b = pairs[x]
                            better = True
                        elif Dm[a, d] + Dm[b, c] < now - 1e-9:
                            pairs[x], pairs[y] = (a, d), (b, c)
                            a, b = pairs[x]
                            better = True
                    if free:
                        f = free[0]
                        a, b = pairs[x]
                        if Dm[a, f] < Dm[a, b] - 1e-9:
                            pairs[x], free[0] = (a, f), b
                            better = True
                        elif Dm[b, f] < Dm[a, b] - 1e-9:
                            pairs[x], free[0] = (b, f), a
                            better = True
                if not better:
                    break
            if free:
                end_node = int(odd[free[0]])
            for a, b in pairs:
                cur = int(odd[b])
                src = int(odd[a])
                while cur != src:
                    prv = int(pred[a, cur])
                    if prv < 0:
                        raise ArtError("no way along the lines between two ends (the graph is connected: an internal error)")
                    extra[best[(min(prv, cur), max(prv, cur))]] += 1
                    cur = prv
        # Hierholzer over every pass
        adj = [[] for _ in range(N)]
        inst = []       # (edge, pass)
        for k, (u, v, e) in enumerate(E):
            for p in range(mult[k] + extra[k]):
                inst.append((k, p))
                adj[u].append(len(inst) - 1)
                if v != u:
                    adj[v].append(len(inst) - 1)
        used = bytearray(len(inst))
        ptr = [0] * N
        stack = [(start, -1)]
        walk = []
        while stack:
            v, e_in = stack[-1]
            lst = adj[v]
            while ptr[v] < len(lst) and used[lst[ptr[v]]]:
                ptr[v] += 1
            if ptr[v] == len(lst):
                stack.pop()
                walk.append((v, e_in))
            else:
                i = lst[ptr[v]]
                used[i] = 1
                k = inst[i][0]
                u, w, _ = E[k]
                stack.append((w if u == v else u, i))
        if not all(used):
            raise ArtError("the tour missed lines (an internal error)")
        walk.reverse()
        # A bold line's passes stop at its end; where it ends at a corner, at a line it
        # runs into or in the open, they go on by half its width, which squares the
        # corner. Not where another line carries straight on from it.
        tang = [[None, None] for _ in E]
        at = [[] for _ in range(N)]
        for k, (u, v, e) in enumerate(E):
            P = e[0]
            for end, (a, b, node) in enumerate(((P[0], P[1], u), (P[-1], P[-2], v))):
                dx, dy = a[0] - b[0], a[1] - b[1]
                d = math.hypot(dx, dy) or 1.0
                tang[k][end] = (dx / d, dy / d)
                at[node].append((k, end))
        extend = [[True, True] for _ in E]
        for node in range(N):
            for k, end in at[node]:
                t = tang[k][end]
                for k2, end2 in at[node]:
                    if (k2, end2) != (k, end) and t[0] * tang[k2][end2][0] + t[1] * tang[k2][end2][1] < -0.8:
                        extend[k][end] = False
                        break
        out = [(0.0, 0.0)]
        prev = start
        ink = again = 0.0
        for v, i in walk[1:]:
            k, p = inst[i]
            u, w, e = E[k]
            total = mult[k] + extra[k]
            if p < mult[k]:
                ink += length[k]
            elif not self.unicursal:
                again += length[k]
            else:
                ink += length[k]
            passes = total if self.unicursal else mult[k]
            q = p if self.unicursal else p % mult[k]
            if e[2] == "frame":
                off = q * PITCH         # inwards from the edge (the frame runs clockwise on the screen)
            else:
                off = (q - (passes - 1) / 2.0) * PITCH
            pts = offset_polyline(e[0], off, loop=(u == w))
            half = (passes - 1) / 2.0 * PITCH
            if half > 0 and e[2] not in ("frame", "hatch") and u != w:
                if extend[k][0]:
                    pts.insert(0, (pts[0][0] + tang[k][0][0] * half, pts[0][1] + tang[k][0][1] * half))
                if extend[k][1]:
                    pts.append((pts[-1][0] + tang[k][1][0] * half, pts[-1][1] + tang[k][1][1] * half))
            forward = (u == prev)
            if u == w:
                forward = True
            out += pts if forward else pts[::-1]
            prev = v
        self.stats = {"ink": ink, "again": again, "nodes": N, "edges": len(E), "odd": int(len(odd)), "end": tuple(pos[end_node]),
                      "hatch": float(sum(polylen(z[0]) for z in hatch)), "links": self._links}
        return tidy(out)


def offset_polyline(points, d, loop=False):
    """The polyline moved d units to its left-hand normal (mitred, at most twice d at a corner)."""
    P = np.asarray(points, float)
    if abs(d) < 1e-9 or len(P) < 2:
        return [tuple(p) for p in P]
    seg = np.diff(P, axis=0)
    L = np.hypot(seg[:, 0], seg[:, 1])
    keep = np.concatenate([[True], L > 1e-9])
    P = P[keep]
    if len(P) < 2:
        return [tuple(p) for p in P]
    seg = np.diff(P, axis=0)
    L = np.hypot(seg[:, 0], seg[:, 1])
    nrm = np.stack([-seg[:, 1] / L, seg[:, 0] / L], axis=1)
    out = np.empty_like(P)
    out[0] = P[0] + d * nrm[0]
    out[-1] = P[-1] + d * nrm[-1]
    if len(P) > 2:
        m = nrm[:-1] + nrm[1:]
        ml = np.hypot(m[:, 0], m[:, 1])
        flat = ml < 1e-6
        m[flat] = nrm[1:][flat]
        ml[flat] = 1.0
        m /= ml[:, None]
        cosh = np.clip((m * nrm[1:]).sum(1), 0.5, 1.0)
        out[1:-1] = P[1:-1] + m * (d / cosh)[:, None]
    if loop and len(P) > 3:
        m = nrm[0] + nrm[-1]
        ml = math.hypot(m[0], m[1])
        if ml > 1e-6:
            m /= ml
            c = max(0.5, float((m * nrm[0]).sum()))
            out[0] = out[-1] = P[0] + m * (d / c)
    return [tuple(p) for p in out]


def tidy(points, tol=0.04):
    """Inside the area, without repeated points and without points on straight runs."""
    P = np.asarray(points, float)
    P[:, 0] = np.clip(P[:, 0], 0.0, W)
    P[:, 1] = np.clip(P[:, 1], 0.0, H)
    out = [tuple(P[0])]
    for p in P[1:]:
        if abs(p[0] - out[-1][0]) > 1e-3 or abs(p[1] - out[-1][1]) > 1e-3:
            out.append((float(p[0]), float(p[1])))
    if len(out) < 3:
        return out
    return [tuple(q) for q in LineString(out).simplify(tol, preserve_topology=False).coords]


# ---- one stroke written by hand (a turtle) ------------------------------------------------
class Pen:
    """A single stroke built point by point, for pictures written as one line directly."""

    def __init__(self, x=0.0, y=0.0):
        self.p = [(float(x), float(y))]

    @property
    def at(self):
        return self.p[-1]

    def to(self, x, y):
        self.p.append((float(x), float(y)))
        return self

    def by(self, dx, dy):
        x, y = self.p[-1]
        return self.to(x + dx, y + dy)

    def path(self, points):
        self.p += [tuple(map(float, q)) for q in points]
        return self

    def route(self):
        return tidy(self.p)


# ---- output ---------------------------------------------------------------------------
def route_length(route):
    return polylen(route)


def check_route(route):
    """What every drawing must hold; returns the problems found."""
    P = np.asarray(route, float)
    problems = []
    if P[:, 0].min() < -1e-6 or P[:, 1].min() < -1e-6 or P[:, 0].max() > W + 1e-6 or P[:, 1].max() > H + 1e-6:
        problems.append("leaves the area")
    if math.hypot(P[0][0], P[0][1]) > 0.5:
        problems.append("does not start at the corner")
    return problems


def write_svg(path, route, title, comment):
    """The route as an SVG the device draws as written: pieces of at most MAX_SHAPE
    points, each starting where the one before ended."""
    pts = [(round(x, 1), round(y, 1)) for x, y in route]
    dedup = [pts[0]]
    for p in pts[1:]:
        if p != dedup[-1]:
            dedup.append(p)
    parts = []
    for i in range(0, max(len(dedup) - 1, 0), MAX_SHAPE - 1):
        chunk = dedup[i:i + MAX_SHAPE]
        if len(chunk) < 2:
            continue
        parts.append('<path d="M' + " L".join(f"{x:g} {y:g}" for x, y in chunk) + '"/>')
    with open(path, "w") as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n')
        f.write(f"<!-- {comment} -->\n")
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W:g} {H:g}" width="{W:g}" height="{H:g}" data-sot-order="as-written">\n')
        f.write(f'<g fill="none" stroke="#111" stroke-width="{LINE}" stroke-linecap="round" stroke-linejoin="round">\n')
        f.write("\n".join(parts))
        f.write("\n</g>\n</svg>\n")
    return len(parts), len(dedup)


def read_svg_route(path):
    """The shapes of a drawing written by write_svg: a list of point lists."""
    import re
    text = open(path).read()
    shapes = []
    for d in re.findall(r'<path d="([^"]*)"', text):
        nums = [float(v) for v in re.findall(r"-?\d+(?:\.\d+)?", d)]
        shapes.append(list(zip(nums[0::2], nums[1::2])))
    return shapes, text
