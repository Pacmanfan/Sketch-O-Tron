// Sketch-O-Tron CAD — removable covers (revision 2). No screws.
//
//   gear_cover   low cap over one gear pair. It SNAPS into the body: three
//                tongues of its wall pass through slots in the deck and hook
//                under it. Each tongue is a piece of the cover wall freed by
//                two slits up to the roof, so it is long enough to flex. The
//                hook faces are sloped: press the cover on, pull it off
//                firmly — no tool. It also keeps the knob gear in the body
//                (a boss inside the cover sits just above the gear). The same
//                part fits both sides when motor_angle = 0.
//   pinion_cap   small cap over the end of a motor shaft, pressed into the
//                cover. The shaft is the tallest part of the hardware; the
//                cap covers only it, so the gear cover stays low.
//   base plate   see electronics_compartment.scad.
// Print: gear cover roof down, cap roof down; no supports.
include <../config.scad>
use <../lib/util.scad>

// Outline of the right-hand gear cover in plan view.
module cover_outline() {
    hull() {
        translate([knob_x, knob_y]) circle(r = r_cover_knob);
        translate([motor_x, motor_y]) circle(r = r_cover_pinion);
        translate(lug_c) circle(r = lug_r);
    }
}
// Outline of the deck under it: wider, so that the snap slots are inside the deck.
module cover_seat_outline() { offset(r = 3) cover_outline(); }

cap_hole_d = pinion_hub_d + 4;    // opening in the gear cover for the pinion hub and shaft

// A sector of a ring around the Z axis: radii r0..r1, centred on angle a, arc length w at radius rm.
module ring_sector(r0, r1, a, w, rm, z0, z1) {
    da = w / rm * 180 / PI;
    translate([0, 0, z0]) rotate(a - da / 2) rotate_extrude(angle = da) translate([r0, 0]) square([r1 - r0, z1 - z0]);
}

// One snap tongue below the deck top: the wall continues down through the deck and carries the barb.
module snap_tongue(s) {   // s = [cx, cy, R, angle, dir]
    R = s[2];  dir = s[4];  zc = deck_z - 0.15;  z_tip = deck_z - snap_reach;
    da = snap_w / R * 180 / PI;
    translate([s[0], s[1], 0]) {
        ring_sector(R - skin, R, s[3], snap_w, R, z_tip, deck_top + 0.01);
        rotate(s[3] - da / 2) rotate_extrude(angle = da)
            if (dir < 0) polygon([[R - skin + 0.01, zc], [R - skin - snap_barb, zc - 0.4], [R - skin - snap_barb, zc - 0.9], [R - skin + 0.01, z_tip]]);
            else polygon([[R - 0.01, zc], [R + snap_barb, zc - 0.4], [R + snap_barb, zc - 0.9], [R - 0.01, z_tip]]);
    }
}
// The two slits that free a tongue from the rest of the cover wall.
module snap_slits(s) {
    R = s[2];
    translate([s[0], s[1], 0]) for (k = [-1, 1])
        ring_sector(R - skin - 0.5, R + 0.5, s[3] + k * (snap_w / 2 + snap_slit / 2) / R * 180 / PI, snap_slit, R, deck_top - 1, cover_top - skin - 1.5);
}
// Thins the tongue to snap_t on the side away from its barb, so that it bends easily.
module snap_thin(s) {
    R = s[2];  cut = skin - snap_t;
    translate([s[0], s[1], 0])
        if (s[4] < 0) ring_sector(R - cut, R + 0.5, s[3], snap_w, R, deck_z - snap_reach - 1, cover_top - skin - 1.5);
        else ring_sector(R - skin - 0.5, R - skin + cut, s[3], snap_w, R, deck_z - snap_reach - 1, cover_top - skin - 1.5);
}
// The slot in the deck for a tongue: room for the barb to pass and for the tongue to give way.
module snap_slot(s) {
    R = s[2];  dir = s[4];
    r0 = dir < 0 ? R - skin - 0.2 : R - skin - snap_barb - 0.3;
    r1 = dir < 0 ? R + snap_barb + 0.3 : R + 0.2;
    translate([s[0], s[1], 0]) ring_sector(r0, r1, s[3], snap_w + 1.2, R, deck_z - 1, deck_top + 1);
}

module gear_cover() {
    color(c_cover) difference() {
        union() {
            difference() {
                translate([0, 0, deck_top]) linear_extrude(cover_top - deck_top) cover_outline();
                translate([0, 0, deck_top - 1]) linear_extrude(cover_top - skin - deck_top + 1) offset(delta = -skin) cover_outline();
            }
            // boss over the middle of the knob gear: keeps the gear in the body
            zcyl(12, gear_top + 0.35, cover_top - 0.01, [knob_x, knob_y]);
            for (s = cover_snaps) snap_tongue(s);
        }
        for (s = cover_snaps) { snap_slits(s); snap_thin(s); }
        zcyl(cap_hole_d, cover_top - skin - 1, cover_top + 1, [motor_x, motor_y]);
    }
}

// Cap over a shaft end, on the Z axis at its working height.
module pinion_cap() {
    color(c_cover) difference() {
        union() {
            zcyl(cap_hole_d + 2 * skin, cover_top, cap_top);
            zcyl(cap_hole_d - 2 * press_clr, cover_top - skin, cover_top + 0.01);     // spigot pressed into the cover
        }
        zcyl(cap_hole_d - 2.4, cover_top - skin - 1, cap_top - skin);
    }
}

gear_cover();
translate([motor_x, motor_y]) pinion_cap();
