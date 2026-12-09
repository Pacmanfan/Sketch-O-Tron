// Sketch-O-Tron V2 — the body's outer surface (SOT-MECH-011, concept model): the shells are cut from it.
//
// The body is one smooth closed surface, "the pebble": a plan outline (straight sides, round front corners,
// a bowed front), a top surface and a bottom surface that both roll over to the outline. The outline is the
// body's widest contour and its height follows the beltline, which is level beside the toy and runs down
// to the nose parallel to the dash. The parts (chassis, dash, hood) are cut out of this one surface in lib/parts_v2.scad, so
// they always meet. Every dimension comes from config_v2.scad.
//
//   pebble(g)   the solid inside the surface moved inward by g (g < 0: outward). pebble(0) is the outside,
//               pebble(wall) the cavity
//   above_belt(), below_belt()   the two sides of the seam: the beltline surface Z = belt(Y), raised by
//               seam_dz (the beltline bead is swept along the contour in lib/parts_v2.scad)
include <../config_v2.scad>

function lerp(a, b, t) = a + (b - a) * t;
function clamp(x, a, b) = min(max(x, a), b);
function sstep(a, b, x) = let(t = clamp((x - a) / (b - a), 0, 1)) t * t * (3 - 2 * t);
// quarter ellipse: 0 at t = 0 with a vertical tangent, 1 from t = 1 on
function ell(t) = let(u = 1 - clamp(t, 0, 1)) sqrt(max(0, 1 - u * u));
// smooth minimum of a and b over a width k
function smin(a, b, k) = let(h = clamp(0.5 + 0.5 * (b - a) / k, 0, 1)) lerp(b, a, h) - k * h * (1 - h);
function smax(a, b, k) = -smin(-a, -b, k);

// --- the beltline: height of the widest contour at a distance y behind the toy's front edge. Level beside
//     the toy, then parallel to the dash and belt_drop below it, levelling at the nose. Because it is always
//     more than a wall below the top surface, the split along it leaves the whole roof to the upper parts.
function belt(y) = smax(belt_z_nose, smin(belt_z, dash_z(y) - belt_drop, belt_knee), 2);

// --- the top before it rolls over to the outline: the dash plane, levelled off at the crest, with the
//     rounded rear lip in front of the drawing window
function dash_z(y) = dash_z0 + (y - dash_y0) * tan(dash_angle);
function lip_z() = hood_under_z + lip_h;
function top_raw(x, y) = let(base = smin(dash_z(y), crest_z, crest_blend))
    y >= collar_rear_y ? lip_z() : lerp(lip_z(), base, ell((collar_rear_y - y) / roll_rear));
// --- the underside: the console's belly, stepping up to the plate under the toy
function bot_raw(x, y) = lerp(belly_z, -plate_t, sstep(belly_step[0], belly_step[1], y));

// --- plan outline, counter-clockwise from the rear right corner: [x, y, nx, ny] with the outward normal
function _arc(cx, cy, r, a0, a1, n, first = 0) = [for (i = [first : n]) let(a = a0 + (a1 - a0) * i / n) [cx + r * cos(a), cy + r * sin(a), cos(a), sin(a)]];
function _line(p0, p1, nx, ny, n) = [for (i = [1 : n - 1]) let(t = i / n) [lerp(p0[0], p1[0], t), lerp(p0[1], p1[1], t), nx, ny]];
function outline_base() = let(hw = body_half_w, rr = 10, rc = plan_corner_r, rb = plan_bow_r, ys = plan_side_y0, yr = plan_rear_y,
        by = plan_bow_cy, a_l = 360 + atan2(ys - by, -(hw - rc)), a_r = 360 + atan2(ys - by, hw - rc))
    concat(
        _arc(hw - rr, yr - rr, rr, 0, 90, 6),
        _line([hw - rr, yr], [-(hw - rr), yr], 0, 1, 46),
        _arc(-(hw - rr), yr - rr, rr, 90, 180, 6),
        _line([-hw, yr - rr], [-hw, ys], -1, 0, 50),
        _arc(-(hw - rc), ys, rc, 180, a_l, 16),
        _arc(0, by, rb, a_l, a_r, 96, 1),
        _arc(hw - rc, ys, rc, a_r, 360, 16, 1),
        _line([hw, ys], [hw, yr - rr], 1, 0, 50));
function outline(g = 0) = [for (p = outline_base()) [p[0] - g * p[2], p[1] - g * p[3], p[2], p[3]]];

pebble_c = [0, -10];   // [D] the point the rings shrink toward
pebble_rings = 46;     // [D]
function _ring_t(k) = 1 - pow(k / pebble_rings, 1.9);

// one vertex of the top (side = 1) or bottom (side = -1) surface: outline point o, ring k, inward offset g
function _vert(o, k, g, side) = let(
        t = _ring_t(k), x = lerp(pebble_c[0], o[0], t), y = lerp(pebble_c[1], o[1], t),
        d = (1 - t) * ((o[0] - pebble_c[0]) * o[2] + (o[1] - pebble_c[1]) * o[3]),      // distance in from the outline
        nose = pow(clamp(-o[3], 0, 1), 2),
        e = belt(o[1]),
        r = max(1, (side > 0 ? lerp(roll_top, roll_top_nose, nose) : lerp(roll_bot, roll_bot_nose, nose)) - g),
        raw = side > 0 ? max(top_raw(x, y) - g, e + 0.3) : min(bot_raw(x, y) + g, e - 0.3))
    [x, y, e + (raw - e) * ell(d / r)];

module pebble(g = 0) {
    ol = outline(g);
    m = len(ol);
    n = pebble_rings;
    cz_t = max(top_raw(pebble_c[0], pebble_c[1]) - g, belt(pebble_c[1]) + 0.3);
    cz_b = min(bot_raw(pebble_c[0], pebble_c[1]) + g, belt(pebble_c[1]) - 0.3);
    // vertices: ring 0 (shared), top rings 1..n-1, top centre, bottom rings 1..n-1, bottom centre
    pts = concat(
        [for (o = ol) _vert(o, 0, g, 1)],
        [for (k = [1 : n - 1]) for (o = ol) _vert(o, k, g, 1)],
        [[pebble_c[0], pebble_c[1], cz_t]],
        [for (k = [1 : n - 1]) for (o = ol) _vert(o, k, g, -1)],
        [[pebble_c[0], pebble_c[1], cz_b]]);
    tc = n * m;                 // top centre
    b0 = n * m + 1 - m;         // bottom ring k starts at b0 + k * m (k >= 1)
    bc = b0 + n * m;            // bottom centre
    function ti(k, i) = k * m + (i % m);
    function bi(k, i) = k == 0 ? (i % m) : b0 + k * m + (i % m);
    faces = concat(
        [for (k = [0 : n - 2]) for (i = [0 : m - 1]) [ti(k, i), ti(k + 1, i), ti(k + 1, i + 1), ti(k, i + 1)]],
        [for (i = [0 : m - 1]) [ti(n - 1, i), tc, ti(n - 1, i + 1)]],
        [for (k = [0 : n - 2]) for (i = [0 : m - 1]) [bi(k, i), bi(k, i + 1), bi(k + 1, i + 1), bi(k + 1, i)]],
        [for (i = [0 : m - 1]) [bi(n - 1, i), bi(n - 1, i + 1), bc]]);
    polyhedron(pts, faces, convexity = 6);
}

// 2D shapes in the (Y, Z) plane become solids along X
module yz_extrude(h = 320) rotate([90, 0, 90]) linear_extrude(height = h, center = true, convexity = 6) children();
function _belt_pts(dz) = [for (i = [0 : 80]) let(y = -110 + i * 2.5) [y, belt(y) + dz]];
// The seam between the upper and the lower parts lies seam_dz above the pebble's equator: the equator's ring of
// vertices is the beltline itself, and where the beltline is straight its edges lie in a cut made exactly
// there, which leaves the parts without a clean closed surface (REQ-CHAT-20261208-003).
seam_dz = 0.05;     // [C]
function seam_z(y) = belt(y) + seam_dz;                  // the seam's height (the parts' faces there)
module above_belt() yz_extrude() polygon(concat(_belt_pts(seam_dz), [[90, 120], [-110, 120]]));
module below_belt() yz_extrude() polygon(concat(_belt_pts(seam_dz), [[90, -60], [-110, -60]]));
