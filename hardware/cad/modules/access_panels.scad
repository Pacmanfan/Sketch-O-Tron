// Sketch-O-Tron CAD — removable covers (revision 3). No screws.
//
//   gear_cover   low, rounded cap over one gear pair. It SNAPS into the body:
//                three tongues hang from its roof, pass through the slots in
//                the deck and hook under it. Each tongue lies against the slot
//                edge its barb hooks under (cover_tongue_clr), and the front
//                tongue's barb faces the other way from the two rear ones, so
//                the three hold the cover in every direction
//                (REQ-CHAT-20261128-001). Press on, pull off firmly, no tool.
//                A ring inside the cover sits just above the knob gear's top
//                face and keeps the gear in the body. The same part fits both
//                sides when motor_angle = 0.
//                Revision 3 (REQ-CHAT-20261129-003): the owner's covers broke at
//                their tongues. A tongue is printed standing, so bending it
//                pulls the layers apart; the old ones were curved, 1.4 mm thick
//                all the way and met the roof at a sharp corner. The new ones
//                are flat, taper from 1.6 to 0.8 mm, are 2.5 mm longer, have a
//                2 mm fillet at the root on the stretched face and bend 0.65 mm
//                instead of 0.9 (stress at the root about 10 MPa instead of 23:
//                report.scad). They sit inside the wall: the cover's outline has
//                a lobe over each knob tongue and a larger front lobe, so the
//                outside has no windows, and every outside edge is rounded.
//   pinion_cap   cap over the end of a motor shaft: a spigot plugs into the
//                cover's opening and the body sits on the roof, as on the
//                first caps (REQ-CHAT-20261129-004); round top never wider
//                than the body (REQ-CHAT-20261129-003).
//                The shaft is the tallest part of the hardware; the cap covers
//                only it, so the gear cover stays low.
//   base plate   see electronics_compartment.scad.
// Print: gear cover roof down, no supports (its top edge rounds off to a 45
// degree face at the bed). Cap standing on its spigot, no supports (a 1.1 mm
// ledge under the body; its hollow has a 45 degree roof); use a brim.
include <../config.scad>
use <../lib/util.scad>

// Outline of the right-hand gear cover in plan view AS THE PRINTED BODY WAS CUT TO IT (frozen: the deck's seat and the
// ears follow it). The cover itself is gear_cover_outline().
module cover_outline() {
    hull() {
        translate([knob_x, knob_y]) circle(r = r_cover_knob);
        translate([motor_x, motor_y]) circle(r = r_cover_pinion);
        translate(lug_c) circle(r = lug_r);
    }
}
// Outline of the deck under it: wider, so that the snap slots are inside the deck.
module cover_seat_outline() { offset(r = 3) cover_outline(); }

// Plan outline of the gear cover (revision 3): the body's outline, a lobe over each knob tongue and a larger front lobe.
module gear_cover_outline() {
    hull() {   // finer facets than the rest of the model: the outline is what the hand feels
        $fa = 1.5; $fs = 0.3;
        translate([knob_x, knob_y]) circle(r = r_cover_knob);
        translate([motor_x, motor_y]) circle(r = r_cover_pinion);
        translate(lug_c) circle(r = cover_lug_r);
        for (s = cover_snaps) if (s[4] < 0) translate([s[0] + cover_lobe_c * cos(s[3]), s[1] + cover_lobe_c * sin(s[3])]) circle(r = cover_lobe_r);
    }
}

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

// ---- the cover's shell: an outer and an inner solid, each the hull of slices of the outline --------------------------
function _arc(c, r, a0, a1, n) = [for (i = [0 : n]) c + r * [cos(a0 + (a1 - a0) * i / n), sin(a0 + (a1 - a0) * i / n)]];
// Outer profile as [inset from the outline, height] from the rim up to the roof: rounded bottom edge, wall, round top
// edge down to the cover_round_end slope, a straight face at that slope, and a blend into the flat roof.
function cover_outer_profile() =
    let(f = cover_round, e = cover_round_end, b = cover_top_blend, rr = cover_rim_round[0],
        p1 = [f - f * cos(e), cover_top - f + f * sin(e)],             // end of the round
        xd = p1[0] + (cover_top - p1[1]) * tan(e),                      // where the straight face would meet the roof
        lb = b * tan((90 - e) / 2),
        cb = [xd + lb, cover_top - b])
    concat(_arc([rr, deck_top + rr], rr, 270, 180, 6), _arc([f, cover_top - f], f, 180, 180 - e, 10), _arc(cb, b, 180 - e, 90, 4));
// Inner profile (the cavity): open below the rim, a chamfer at the rim's inner edge, the wall, the inside corner, the ceiling.
function cover_inner_profile() =
    let(w = cover_wall, ri = cover_inner_r, rr = cover_rim_round[1])
    concat([[w - rr, deck_top - 1], [w - rr, deck_top]], [[w, deck_top + rr]], _arc([w + ri, cover_ceiling - ri], ri, 180, 90, 6));
module cover_solid(profile) {
    hull() for (p = profile) translate([0, 0, min(p[1], cover_top - 0.01)]) linear_extrude(0.01) offset(delta = -p[0]) gear_cover_outline();
}

// ---- tongues (revision 3) -----------------------------------------------------------------------------------------
// In the tongue's frame: u along the snap's axis (outward from the snap's centre), v across, z up.
// The barb hooks under the slot's inner edge (an arc of radius rin round the snap's centre) by cover_barb, measured
// along u at every point across the tongue, so the barb clears the edge everywhere when the tongue has bent
// cover_barb + cover_tongue_clr. The cut that shapes it is the slot's edge circle moved along u, height by height:
// its holding face passes through the slot's lower edge at cover_barb_face to the deck, then a short flat, then the
// lead-in down to the tongue's end.
module barb_cut(s) {
    rin = slot_r(s)[0];  t = tan(cover_barb_face);
    prof = [[deck_z + 1, -1 / t], [deck_z + cover_preload, 0], [cover_barb_z, cover_barb], [cover_barb_z - 0.2, cover_barb], [cover_tip_z - 0.01, -(cover_tongue_clr + 0.4)]];   // [z, shift of the circle toward the centre]
    for (i = [0 : len(prof) - 2]) hull() for (p = [prof[i], prof[i + 1]])
        translate([-p[1], 0, p[0]]) cylinder(r = rin, h = 0.01, $fa = 1, $fs = 0.2);
}
module cover_tongue(s) {   // s = [cx, cy, R, angle, dir]
    r0 = tongue_r0(s);  hw = tongue_hw(s);  rf = cover_root_r;  zc = cover_ceiling;
    z_top = zc + 0.6;      // into the roof
    translate([s[0], s[1], 0]) rotate(s[3]) {
        // the tongue: flat inner face against the slot's edge, tapered on its outer face
        rotate([90, 0, 0]) linear_extrude(2 * hw, center = true)
            polygon([[r0, cover_tip_z], [r0 + cover_tongue_t1, cover_tip_z], [r0 + cover_tongue_t1, deck_z], [r0 + cover_tongue_t0, zc], [r0 + cover_tongue_t0, z_top], [r0, z_top]]);
        // fillet at its root on the inner face (the face in tension when the barb is pushed out)
        rotate([90, 0, 0]) linear_extrude(2 * hw, center = true)
            difference() { translate([r0 - rf, zc - rf]) square([rf + 0.01, rf + 0.6]); translate([r0 - rf, zc - rf]) circle(r = rf, $fs = 0.2); }
        // the barb, trimmed to the slot's angle so that its corners pass the slot's ends
        half = (snap_w + 1.2) / 2 / s[2] * 180 / PI - 0.3;
        intersection() {
            difference() {
                translate([r0 - cover_barb - 2, -hw, cover_tip_z]) cube([cover_barb + 2 + cover_tongue_t1, 2 * hw, deck_z + 0.6 - cover_tip_z]);
                barb_cut(s);
            }
            translate([0, 0, cover_tip_z - 1]) linear_extrude(deck_z - cover_tip_z + 3) polygon([[0, 0], 3 * s[2] * [cos(half), -sin(half)], 3 * s[2] * [cos(half), sin(half)]]);
        }
    }
}

module gear_cover() {
    color(c_cover) difference() {
        union() {
            difference() { cover_solid(cover_outer_profile()); cover_solid(cover_inner_profile()); }
            // ring over the knob gear's top face, just clear of it: keeps the gear in the body (the gear is open in the middle)
            translate([knob_x, knob_y, 0]) difference() { zcyl(2 * cover_ring[1], gear_top + 0.35, cover_ceiling + 0.01); zcyl(2 * cover_ring[0], gear_top, cover_top); }
            for (s = cover_snaps) cover_tongue(s);
            // collar under the roof round the cap opening: holds the cap's spigot (REQ-CHAT-20261129-004)
            zcyl(cap_hole_d + 2 * cap_collar_w, cover_ceiling - cap_collar_h, cover_ceiling + 0.01, [motor_x, motor_y]);
        }
        // opening for the pinion's hub and the cap's spigot, countersunk at the top
        zcyl(cap_hole_d, cover_ceiling - cap_collar_h - 1, cover_top + 1, [motor_x, motor_y]);
        translate([motor_x, motor_y, cover_top - cap_hole_ch]) cylinder(d1 = cap_hole_d, d2 = cap_hole_d + 2 * cap_hole_ch + 0.02, h = cap_hole_ch + 0.01);
    }
}

// Cap over a shaft end, on the Z axis at its working height. As on the first caps, a spigot plugs into the cover's
// opening and the 26 mm body sits on the cover's roof (REQ-CHAT-20261129-004: 9020b6b had lost both). The spigot flares
// at 45 degrees into the opening's countersink, so the ledge under the body overhangs only cap_cyl_r - cap_spigot_r -
// cap_hole_ch when the cap is printed standing. Round top (REQ-CHAT-20261129-003): a part of a sphere (cap_dome_R)
// joined to the body by a round (cap_dome_blend), never wider than the body. Inside, room for the pinion's hub and the
// shaft end under a 45 degree roof.
function cap_profile() =
    let(rs = cap_spigot_r, rc = cap_cyl_r, rb = cap_dome_blend, R = cap_dome_R, zs = cap_sphere_z, zb = cap_blend_z,
        at = atan2(zb - zs, rc - rb), n = 24,
        ri = cap_bore_r, zr = cap_bore_top, rp = cap_pocket_r, zp = cap_pocket_top)
    concat([[ri, cover_top - cap_spigot_len], [rs, cover_top - cap_spigot_len], [rs, cover_top - cap_hole_ch],
            [rs + cap_hole_ch, cover_top], [rc, cover_top]],                                                // spigot, flare, seat on the roof
           [for (i = [0 : n]) let(a = at * i / n) [rc - rb + rb * cos(a), zb + rb * sin(a)]],        // the round, from the body
           [for (i = [1 : 2 * n]) let(a = at + (90 - at) * i / (2 * n)) [R * cos(a), zs + R * sin(a)]],   // the sphere, to the axis at cap_top
           [[0, zp], [rp, zp], [ri, zr]]);
module pinion_cap() {
    color(c_cover) rotate_extrude($fa = 1.5, $fs = 0.3) polygon(cap_profile());
}

gear_cover();
translate([motor_x, motor_y]) pinion_cap();
