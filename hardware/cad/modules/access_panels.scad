// Sketch-O-Tron CAD — removable covers (revision 2). No screws.
//
//   gear_cover   low cap over one gear pair. It SNAPS into the body: three
//                tongues hang from its roof, pass through slots in the deck
//                and hook under it. REQ-CHAT-20261128-001: the slots in the
//                printed body are 1.5 mm wider than a tongue on the side away
//                from its barb, and all three had that room toward the back,
//                so the old cover slid back, its 0.4 mm barbs came free and it
//                lifted off. Now each tongue lies against the slot edge its
//                barb hooks under (cover_tongue_clr), the front tongue's barb
//                faces the other way, so the three tongues hold the cover in
//                every direction, and each barb reaches 0.85 mm under the
//                deck with a 45 degree holding face: press on, pull off
//                firmly, no tool. A ring inside the cover sits just above the
//                knob gear's top face and keeps the gear in the body. The
//                same part fits both sides when motor_angle = 0.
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


// A sector of a ring around the Z axis: radii r0..r1, centred on angle a, arc length w at radius rm.
module ring_sector(r0, r1, a, w, rm, z0, z1) {
    da = w / rm * 180 / PI;
    translate([0, 0, z0]) rotate(a - da / 2) rotate_extrude(angle = da) translate([r0, 0]) square([r1 - r0, z1 - z0]);
}

// The slot in the deck for a tongue (part of the MAIN BODY, frozen: unchanged since the body was printed): room for the barb to pass and for the tongue to give way.
module snap_slot(s) {
    R = s[2];  dir = s[4];
    r0 = dir < 0 ? R - skin - 0.2 : R - skin - snap_barb - 0.3;
    r1 = dir < 0 ? R + snap_barb + 0.3 : R + 0.2;
    translate([s[0], s[1], 0]) ring_sector(r0, r1, s[3], snap_w + 1.2, R, deck_z - 1, deck_top + 1);
}

// One tongue of the cover: hangs from the roof, lies against the slot's INNER edge and hooks under it there
// (for all three snaps: the front one's barb now faces inward too). The room to flex is outward.
module cover_tongue(s) {   // s = [cx, cy, R, angle, dir]
    R = s[2];  rin = slot_r(s)[0];
    r0 = rin + cover_tongue_clr;  r1 = r0 + cover_tongue_t;  rt = rin - cover_barb;
    zt = deck_z + cover_preload + (r0 - rin) * tan(cover_barb_face);   // top of the holding face at the tongue: the face passes through the slot's lower edge
    zb = zt - (r0 - rt) * tan(cover_barb_face);                       // the barb's tip
    z_tip = deck_z - snap_reach;
    translate([s[0], s[1], 0]) {
        ring_sector(r0, r1, s[3], cover_tongue_w, R, z_tip, cover_top - skin + 0.01);
        da = cover_tongue_w / R * 180 / PI;
        rotate(s[3] - da / 2) rotate_extrude(angle = da) polygon([[r0 + 0.01, zt], [rt, zb], [rt, zb - 0.2], [r0 + 0.01, z_tip]]);
    }
}
// The window in the cover's wall around a tongue: the tongue must not be tied to the wall, and needs room to flex outward.
module cover_tongue_window(s) {
    R = s[2];  rin = slot_r(s)[0];  r0 = rin + cover_tongue_clr;
    translate([s[0], s[1], 0]) ring_sector(min(r0, R - skin) - 0.5, max(R, slot_r(s)[1]) + 1, s[3], cover_tongue_w + 2 * snap_slit, R, deck_top - 1, cover_top - skin);
}

module gear_cover() {
    color(c_cover) difference() {
        union() {
            difference() {
                translate([0, 0, deck_top]) linear_extrude(cover_top - deck_top) cover_outline();
                translate([0, 0, deck_top - 1]) linear_extrude(cover_top - skin - deck_top + 1) offset(delta = -skin) cover_outline();
                for (s = cover_snaps) cover_tongue_window(s);
            }
            // ring over the knob gear's top face, just clear of it: keeps the gear in the body (the gear is open in the middle)
            translate([knob_x, knob_y, 0]) difference() { zcyl(2 * cover_ring[1], gear_top + 0.35, cover_top - 0.01); zcyl(2 * cover_ring[0], gear_top, cover_top); }
            for (s = cover_snaps) cover_tongue(s);
        }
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
