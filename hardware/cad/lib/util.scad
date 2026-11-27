// Sketch-O-Tron CAD — small geometry helpers shared by all modules.

// Box given by two corners.
module box(a, b) {
    translate([min(a[0], b[0]), min(a[1], b[1]), min(a[2], b[2])])
        cube([abs(b[0] - a[0]), abs(b[1] - a[1]), abs(b[2] - a[2])]);
}

// 2D rectangle with rounded corners, given by two corners.
module rrect(a, b, r) {
    rr = min(r, abs(b[0] - a[0]) / 2 - 0.01, abs(b[1] - a[1]) / 2 - 0.01);
    hull() for (x = [min(a[0], b[0]) + rr, max(a[0], b[0]) - rr], y = [min(a[1], b[1]) + rr, max(a[1], b[1]) - rr])
        translate([x, y]) circle(r = rr);
}

// Box with rounded vertical edges.
module rbox(a, b, r) {
    translate([0, 0, min(a[2], b[2])]) linear_extrude(abs(b[2] - a[2])) rrect(a, b, r);
}

// Vertical cylinder between two heights.
module zcyl(d, z0, z1, pos = [0, 0]) {
    translate([pos[0], pos[1], min(z0, z1)]) cylinder(d = d, h = abs(z1 - z0));
}

// Vertical slot (a hole that is elongated along Y by +/- travel).
module yslot(d, travel, z0, z1, pos = [0, 0]) {
    hull() for (s = [-1, 1]) zcyl(d, z0, z1, [pos[0], pos[1] + s * travel]);
}

// Hexagonal prism, across-flats size af.
module hexprism(af, z0, z1, pos = [0, 0]) {
    translate([pos[0], pos[1], min(z0, z1)]) cylinder(d = af / cos(30), h = abs(z1 - z0), $fn = 6);
}

// Row of parallel ventilation slots filling the rectangle a..b (2D corners) in
// the XY plane, slots running along Y, cut between z0 and z1.
module vent_slots_y(a, b, z0, z1, w, gap) {
    n = floor((abs(b[0] - a[0]) + gap) / (w + gap));
    used = n * w + (n - 1) * gap;
    x0 = min(a[0], b[0]) + (abs(b[0] - a[0]) - used) / 2;
    for (i = [0 : 1 : n - 1])
        translate([0, 0, min(z0, z1)]) linear_extrude(abs(z1 - z0))
            rrect([x0 + i * (w + gap), min(a[1], b[1])], [x0 + i * (w + gap) + w, max(a[1], b[1])], w / 2);
}

// Mirror copies: children() and their mirror image in X.
module both_sides() {
    children();
    mirror([1, 0, 0]) children();
}

// Involute spur gear outline (2D). m = module, z = teeth.
function _inv_pt(rb, t) = [rb * (cos(t) + t * PI / 180 * sin(t)), rb * (sin(t) - t * PI / 180 * cos(t))];
module gear2d(m, z, pressure = 20, backlash = 0.1) {
    rp = m * z / 2;  rb = rp * cos(pressure);  ra = rp + m;  rf = max(rp - 1.25 * m, 0.1);
    tmax = sqrt(max((ra / rb) * (ra / rb) - 1, 0)) * 180 / PI;        // roll angle at the tip
    tp = sqrt(max((rp / rb) * (rp / rb) - 1, 0)) * 180 / PI;          // roll angle at the pitch circle
    inv_p = tp - atan(tp * PI / 180);                                   // involute angle at the pitch circle
    half = 90 / z - backlash / rp * 90 / PI + inv_p;                    // half tooth angle at the base circle
    steps = 6;
    flank = [for (i = [0 : steps]) _inv_pt(rb, tmax * i / steps)];
    tooth = concat(
        [[rf * cos(-half), rf * sin(-half)]],
        [for (p = flank) [p[0] * cos(-half) - p[1] * sin(-half), p[0] * sin(-half) + p[1] * cos(-half)]],
        [for (i = [steps : -1 : 0]) let (p = flank[i]) [p[0] * cos(half) + p[1] * sin(half), p[0] * sin(half) - p[1] * cos(half)]],
        [[rf * cos(half), rf * sin(half)]]);
    union() {
        circle(r = rf, $fn = z * 4);
        for (i = [0 : z - 1]) rotate(i * 360 / z) polygon(tooth);
    }
}

// Herringbone (double helical) involute gear, face width w, standing on Z = 0.
// The module is the transverse one, so the centre distance is that of a spur
// pair. helix = helix angle at the pitch circle; hand = +1 or -1: the two
// gears of a pair take opposite hands. The outline at Z = 0 and at Z = w is
// gear2d() unturned, so the mesh phase is set as for a spur gear.
module herringbone_gear(m, z, w, helix = 25, hand = 1, pressure = 20, backlash = 0.1) {
    tw = hand * (w / 2) * tan(helix) / (m * z / 2) * 180 / PI;      // turn of the outline over half the width
    if (helix == 0) linear_extrude(w) gear2d(m, z, pressure, backlash);
    else {
        n = max(4, ceil(w / 2 / 0.4));
        linear_extrude(w / 2 + 0.001, twist = tw, slices = n, convexity = 6) gear2d(m, z, pressure, backlash);
        translate([0, 0, w / 2]) rotate(-tw) linear_extrude(w / 2, twist = -tw, slices = n, convexity = 6) gear2d(m, z, pressure, backlash);
    }
}

// GT2-style pulley outline (2D): z teeth of 2 mm pitch. The groove is an
// approximation of the GT2 profile (round groove, 0.75 deep); print the
// pulley coupon and check it with the belt before relying on it.
module gt2_pulley2d(z, pitch = 2) {
    od = pitch * z / PI - 0.76;
    difference() {
        circle(d = od, $fn = z * 4);
        for (i = [0 : z - 1]) rotate(i * 360 / z) translate([od / 2 - 0.15, 0]) circle(r = 0.62, $fn = 16);
    }
}

// ---- printed screw thread --------------------------------------------------
// A single-start trapezoidal thread made for FDM printing: both flanks stand
// at `flank` degrees to the plane across the axis (45 = prints upright without
// support, whichever way up), the root is one full arc of radius root_r, the
// crest is flat. thread_r() is the radius at the axial distance u (0 .. pitch/2)
// from the middle of a root.
function thread_r(u, d, pitch, depth, flank, root_r) =
    let (rmin = d / 2 - depth, phi = 90 - flank, ut = root_r * sin(phi), rv = rmin - root_r * (1 / cos(phi) - 1))
    u <= ut ? rmin + root_r - sqrt(root_r * root_r - u * u) : min(d / 2, rv + tan(phi) * u);
// Cross-section of the thread at Z = 0. grow enlarges it radially: the nut is
// cut with the screw's own shape grown by the thread clearance.
module thread2d(d, pitch, depth, flank, root_r, grow = 0, n = 120) {
    polygon([for (i = [0 : n - 1]) let (s = pitch * i / n, u = min(s, pitch - s))
        (thread_r(u, d, pitch, depth, flank, root_r) + grow) * [cos(360 * i / n), sin(360 * i / n)]]);
}
// The threaded rod between z0 and z1, right-handed (left = true: left-handed).
// The phase is absolute (the middle of the root is at angle 360 * z / pitch,
// or -360 * z / pitch for a left-hand thread), so a screw and a nut made with
// the same values mesh when the screw is turned by 360 * (its offset) / pitch.
// The section is symmetric, so the same section serves both hands.
module thread(d, pitch, depth, flank, root_r, z0, z1, grow = 0, left = false) {
    h = left ? -1 : 1;
    translate([0, 0, z0]) rotate(h * 360 * z0 / pitch)
        linear_extrude(z1 - z0, twist = -h * 360 * (z1 - z0) / pitch, slices = ceil((z1 - z0) / pitch * 48), convexity = 10)
            thread2d(d, pitch, depth, flank, root_r, grow);
}
