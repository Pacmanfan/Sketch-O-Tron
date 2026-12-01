// Sketch-O-Tron CAD — removable covers (revision 4). No screws.
//
//   gear_cover   domed cover over one gear pair, LOCKED to the body by sliding
//                (REQ-CHAT-20261130-001). Three thick, rigid legs drop through
//                the deck's slots with the cover set cover_slide toward the toy;
//                sliding it toward the user carries a hook on each leg under the
//                deck. The shaft cap, pressed into the cover round the pinion's
//                hub, then stops the cover sliding back: it cannot come off while
//                the cap is in. Nothing bends, so nothing breaks: the snap
//                tongues of revisions 2 and 3 were printed standing and bent
//                across their layers (revision 2 broke; revision 3 held nothing).
//                The cover no longer has the ring over the knob gear (it would
//                hang from the ceiling, which cannot be printed upright): the
//                cap keeps the pinion down and the herringbone keeps the knob
//                gear with it. The same part fits both sides when motor_angle = 0.
//   pinion_cap   cap over the end of a motor shaft: a spigot plugs into the
//                cover's opening and the body sits on the landing at the dome's
//                crown; round top, never wider than the body. Its hollow fits
//                the pinion's hub closely: that is the cover's lock.
//   base plate   see electronics_compartment.scad.
// Print: gear cover upright (dome up), on its three legs; supports from the
// build plate under the rim and inside (both hidden). Cap standing on its
// spigot, no supports (a 1.1 mm ledge, a 45 degree roof inside); use a brim.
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
// Outer profile as [inset from the outline, height]: rounded bottom edge, straight wall, the dome (a quarter ellipse
// rising cover_dome[1] over an inset of cover_dome[0]), flat crown inside.
function cover_outer_profile() =
    let(rr = cover_rim_round, n = 24)
    concat(_arc([rr, deck_top + rr], rr, 270, 180, 6), [[0, cover_wall_top]],
           [for (i = [1 : n]) let(t = 90 * i / n) [cover_dome[0] * (1 - cos(t)), cover_wall_top + cover_dome[1] * sin(t)]]);
// Inner profile (the cavity): open below the rim, the wall, the inside corner, the flat ceiling.
function cover_inner_profile() =
    let(w = cover_wall, ri = cover_inner_r)
    concat([[w, deck_top - 1]], _arc([w + ri, cover_ceiling - ri], ri, 180, 90, 6));
module cover_solid(profile) {
    hull() for (p = profile) translate([0, 0, min(p[1], cover_top - 0.01)]) linear_extrude(0.01) offset(delta = -p[0]) gear_cover_outline();
}

// ---- legs (revision 4) ---------------------------------------------------------------------------------------------
// Plan shapes in body coordinates for snap s (centre K, slot radii rin..rout, angle a, half angle slot_half). Every leg
// shape is the intersection of what fits the slot locked (here) and set back (shifted by -cover_slide in Y here).
function _K(s) = [s[0], s[1]];
module _disc(c, r) { translate(c) circle(r = r, $fa = 0.5, $fs = 0.1); }
module _slot_sides(c, s) {   // the region between the slot's two end lines (radial from c), less cover_leg_clr
    h = slot_half(s);  R = 3 * s[2] + 20;
    offset(delta = -cover_leg_clr) polygon(concat([c], [for (i = [0 : 8]) c + R * [cos(s[3] - h + 2 * h * i / 8), sin(s[3] - h + 2 * h * i / 8)]]));
}
module _both_sides(s) { intersection() { _slot_sides(_K(s), s); _slot_sides(_K(s) - [0, cover_slide], s); } }
// the stem's plan: in the slot, against the edge its hook goes under when locked
module leg_stem_2d(s) {
    rin = slot_r(s)[0];  rout = slot_r(s)[1];  m = cover_leg_clr;  K = _K(s);  Kb = K - [0, cover_slide];
    intersection() {
        _both_sides(s);
        if (s[4] < 0) difference() { _disc(Kb, rout - m); _disc(K, rin + m); }      // knob: hook inward
        else          difference() { _disc(K, rout - m); _disc(Kb, rin + m); }      // front lobe: hook outward
    }
}
// the hook's plan (besides the stem): under the deck when locked, inside the slot when set back
module leg_hook_2d(s) {
    rin = slot_r(s)[0];  rout = slot_r(s)[1];  m = cover_leg_clr;  K = _K(s);  Kb = K - [0, cover_slide];
    intersection() {
        _both_sides(s);
        if (s[4] < 0) difference() { _disc(K, rin + m); _disc(Kb, rin + m); }
        else          difference() { _disc(Kb, rout - m); _disc(K, rout - m); }
    }
}
module leg_stem_hook(s) {
    translate([0, 0, cover_tip_z]) linear_extrude(deck_top + 0.01 - cover_tip_z) leg_stem_2d(s);
    translate([0, 0, cover_tip_z]) linear_extrude(cover_hook_top - cover_tip_z) leg_hook_2d(s);
}
// above the deck a solid block from the stem out into the cover's wall (clipped to the cover's outside)
module leg_block(s) {
    rin = slot_r(s)[0];  m = cover_leg_clr;  K = _K(s);
    translate([0, 0, deck_top]) linear_extrude(cover_ceiling + 0.01 - deck_top) intersection() {
        _both_sides(s);
        difference() { _disc(K, s[2] + 6); _disc(s[4] < 0 ? K : K - [0, cover_slide], rin + m); }
    }
}

// The landing the cap sits on: a cylinder of the cap's radius at the motor axis whose top is the dome's crown, rising
// out of the dome with a 45 degree flare.
module cap_landing() {
    f = cover_landing_flare;
    translate([motor_x, motor_y, 0]) rotate_extrude($fa = 2) polygon([[0, cover_ceiling], [cap_cyl_r + f, cover_ceiling], [cap_cyl_r + f, cover_top - 1 - f],
                                                                      [cap_cyl_r, cover_top - 1], [cap_cyl_r, cover_top], [0, cover_top]]);
}

module gear_cover() {
    color(c_cover) difference() {
        union() {
            difference() {
                union() { cover_solid(cover_outer_profile()); intersection() { cap_landing(); cover_solid([[0, deck_top], [0, cover_top + 1]]); } }
                cover_solid(cover_inner_profile());
            }
            intersection() { cover_solid(cover_outer_profile()); union() for (s = cover_snaps) leg_block(s); }
            for (s = cover_snaps) leg_stem_hook(s);
        }
        // opening for the pinion's hub and the cap's spigot, countersunk at the top
        zcyl(cap_hole_d, cover_ceiling - 1, cover_top + 1, [motor_x, motor_y]);
        translate([motor_x, motor_y, cover_top - cap_hole_ch]) cylinder(d1 = cap_hole_d, d2 = cap_hole_d + 2 * cap_hole_ch + 0.02, h = cap_hole_ch + 0.01);
    }
}

// Cap over a shaft end, on the Z axis at its working height. A spigot plugs into the cover's opening and the body sits
// on the landing (REQ-CHAT-20261129-004). The spigot flares at 45 degrees into the opening's countersink, so the ledge
// under the body overhangs only cap_cyl_r - cap_spigot_r - cap_hole_ch when the cap is printed standing. Round top
// (REQ-CHAT-20261129-003): a part of a sphere (cap_dome_R) joined to the body by a round (cap_dome_blend), never
// wider than the body. Its hollow fits the pinion's hub with cover_lock_play: the cover's lock (REQ-CHAT-20261130-001).
function cap_profile() =
    let(rs = cap_spigot_r, rc = cap_cyl_r, rb = cap_dome_blend, R = cap_dome_R, zs = cap_sphere_z, zb = cap_blend_z,
        at = atan2(zb - zs, rc - rb), n = 24,
        ri = cap_bore_r, zr = cap_bore_top, rp = cap_pocket_r, zp = cap_pocket_top)
    concat([[ri, cover_top - cap_spigot_len], [rs, cover_top - cap_spigot_len], [rs, cover_top - cap_hole_ch],
            [rs + cap_hole_ch, cover_top], [rc, cover_top]],                                                // spigot, flare, seat on the landing
           [for (i = [0 : n]) let(a = at * i / n) [rc - rb + rb * cos(a), zb + rb * sin(a)]],        // the round, from the body
           [for (i = [1 : 2 * n]) let(a = at + (90 - at) * i / (2 * n)) [R * cos(a), zs + R * sin(a)]],   // the sphere, to the axis at cap_top
           [[0, zp], [rp, zp], [cap_step_r, zr], [ri, zr]]);
module pinion_cap() {
    color(c_cover) rotate_extrude($fa = 1.5, $fs = 0.3) polygon(cap_profile());
}

gear_cover();
translate([motor_x, motor_y]) pinion_cap();
