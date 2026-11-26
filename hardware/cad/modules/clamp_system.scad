// Sketch-O-Tron CAD — the clamps (docs/PHYSICAL_DESIGN_SPEC_CLAMP.md, SOT-MECH-007).
//
// One clamp at each side of the toy, behind the gear covers. Each is a small
// C-clamp around the toy's side:
//
//      shoe (fixed, part of the main body)      presses DOWN on the front frame
//      side guide (body lip and tower face)     bears on the toy's side
//      hook (on the swing arm)                  pulls UP on the toy's back
//
//   SWING ARM    hub + hook + thumb tab, one printed part. It hangs on a
//                vertical M4 hex bolt whose head is sunk into the hub from
//                below, so bolt and arm turn and rise together. Released,
//                the hook is cam_lift below the toy's back and the arm swings
//                freely, clamp_ground above the table.
//   CLAMP TOWER  printed part, screwed onto the deck beside the toy. It guides
//                the bolt in a long hole (the bolt is the steel pivot axle),
//                carries the cam, and its inner face is a side guide surface.
//   CAM PLATE    printed, lies in a pocket of the tower and cannot turn. Two
//                ramps: low level, rise, a small crest, the seat, a stop.
//   LOCK LEVER   printed ring with two followers and a handle, under a washer
//                and a self-locking nut on the bolt. Turning it (lever_turn
//                degrees, from pointing outward to pointing to the rear) runs
//                the followers up the ramps: the nut, the bolt, the arm and
//                the hook rise by cam_lift. The followers pass the crest
//                (cam_over) and drop into the seat: over-centre, so it stays
//                locked until the lever is pushed back over the crest.
//   KEY          a key on the hub runs in a groove under the tower: its ends
//                are the swing stops. At the closed end the groove has a
//                deeper pocket of the key's own width; the lifted (locked)
//                arm sits in it and cannot swing: a form fit, not friction.
//                An arm that is not fully closed cannot be lifted at all.
//   ADJUSTMENT   the nut. Turning it moves the hook relative to the shoe:
//                pivot_pitch per turn. A 7 mm open spanner reaches it from
//                the side of the tower; the bolt cannot turn with it (hex
//                head in the hub, arm against its stop).
//
// Clamping force loop: hook -> hub -> bolt head -> bolt -> nut -> washer ->
// lever -> cam plate -> tower -> its flange on the deck -> shoe -> toy. It
// stays inside the tower and the thick strip of deck under its flange; it
// does not pass through the knob gears, the knobs or the CYD mounting.
//
// Everything printed here is rigid (PLA or ABS). The hook is the spring of
// the clamp: a flat cantilever whose stiffness the report states.
include <../config.scad>
use <../lib/util.scad>
use <access_panels.scad>

// ---- helpers ---------------------------------------------------------------
// A slab between z0 and z1 whose lower (down = true) or upper edge is chamfered by c.
module chamfer_slab(z0, z1, c, down = true, n = 4) {
    translate([0, 0, down ? z0 + c : z0]) linear_extrude(z1 - z0 - c) children();
    for (i = [0 : n - 1]) {
        inset = c * (1 - (i + 0.5) / n);
        translate([0, 0, down ? z0 + i * c / n : z1 - (i + 1) * c / n]) linear_extrude(c / n + 0.001) offset(delta = -inset) children();
    }
}
module sector2d(r0, r1, a0, a1) {
    intersection() {
        difference() { circle(r = r1); circle(r = r0); }
        polygon(concat([[0, 0]], [for (t = [a0 : (a1 - a0) / 12 : a1 + 0.001]) 2 * r1 * [cos(t), sin(t)]]));
    }
}
module sector(r0, r1, a0, a1, z0, z1) { translate([0, 0, z0]) linear_extrude(z1 - z0) sector2d(r0, r1, a0, a1); }
// A thin radial plate at angle t: the cam surfaces are hulls of two of these.
module rslice(t, r0, r1, z0, z1) { rotate(t) translate([r0, -0.01, z0]) cube([r1 - r0, 0.02, z1 - z0]); }

// ---- in the main body: front shoes, side guides, tower seats ----------------
// Plan outline of the right-hand shoe: the underside of the ear around the knob
// gear's collar, and the strip behind it along the toy's side, above the hook.
module shoe2d() {
    difference() {
        intersection() {
            union() {
                cover_seat_outline();
                translate([toy_side - shoe_w, clamp_y - tower_half - 1.5]) square([shoe_w + side_clr - 0.2, 2 * tower_half + 3]);
            }
            translate([0, 1]) square([x_guide - 0.2, 300]);              // only over the toy
        }
        translate([knob_x, knob_y]) circle(r = journal_d / 2 + journal_clr + 3 - 0.01);   // not on or near the knob
        for (s = cover_snaps) if (s[4] < 0) translate([s[0], s[1]])        // room for the cover's snap tongues
            sector2d(s[2] - skin - snap_barb - 1.2, s[2] + snap_barb + 1.2, s[3] - (snap_w / 2 + 2.5) / s[2] * 180 / PI, s[3] + (snap_w / 2 + 2.5) / s[2] * 180 / PI);
    }
}
module shoe_strip2d() { translate([toy_side - shoe_w, clamp_y - tower_half - 1.5]) square([shoe_w + side_clr - 0.2, 2 * tower_half + 3]); }

// Added to the main body (right side).
module clamp_body_add() {
    // front shoe: flat, broad, chamfered edge; its lower face is the toy's front face
    chamfer_slab(z_face, deck_z + 0.01, hook_edge) shoe2d();
    // the deck continues over the strip
    translate([0, 0, deck_z]) linear_extrude(deck_t) shoe_strip2d();
    // side guide under the ear
    rbox([x_guide, guide_lip[1], guide_lip[3]], [x_guide + guide_lip[0], guide_lip[2], deck_z + 0.01], 1.2);
    box([x_guide - 0.25, guide_lip[1] + 1.2, z_face], [x_guide + 1, guide_lip[2] - 1.2, deck_z + 0.01]);
}
// Cut from the main body (right side): the threaded inserts for the tower's screws.
module clamp_body_cut() {
    for (p = tower_screws) zcyl(clamp_insert_d, deck_top - clamp_insert_len - 0.6, deck_top + 1, p);
}

// ---- clamp tower (right side, in place) --------------------------------------
module clamp_tower() {
    y0 = clamp_y - tower_half;  y1 = clamp_y + tower_half;
    color(c_tower) difference() {
        union() {
            rbox([x_guide, y0, z_tower0], [tower_x1, y1, z_slot0 + 1.5], 1.5);                    // block: axle guide, cam pocket
            box([x_guide, y0 + 1.5, z_tower0], [pivot_x - slot_half, y1 - 1.5, deck_top]);        // inner wall: side guide surface
            rbox([x_guide, y0, z_tower0], [tower_x1, clamp_y - slot_half, deck_top], 1.5);        // front wall: the web of the C
            rbox([x_guide, clamp_y + slot_half, z_tower0], [pivot_x - 5.2, y1, deck_top], 1.5);   // rear return
            rbox([x_guide, y0, z_slot1], [tower_x1, y1, deck_top], 1.5);                          // roof
            // flange on the deck, clear of the gear cover
            translate([0, 0, deck_top]) linear_extrude(tower_cap_t) difference() {
                rrect([toy_side - 14, y0], [tower_x1, y1], 1.5);
                offset(delta = 0.6) cover_outline();
            }
        }
        translate([pivot_x, clamp_y, 0]) {
            box([-slot_half, -slot_half, z_slot0], [slot_half, slot_half, z_slot0 + 1.6]);          // pocket for the cam plate
            zcyl(pivot_hole, z_tower0 - 1, z_slot0 + 2);                                           // the axle's guide
            sector(hub_r - 4.0, hub_r - 0.1, -arm_open - 20, 20, z_tower0 - 0.01, z_tower0 + key_groove);   // groove: swing stops
            sector(hub_r - 4.0, hub_r - 0.1, -19, 19, z_tower0 - 0.01, z_tower0 + key_h + 0.4);           // pocket: holds the lifted arm
        }
        for (p = tower_screws) {
            zcyl(screw_clear_d, deck_top - 1, deck_top + tower_cap_t + 1, p);
            translate([p[0], p[1], deck_top + tower_cap_t - 1.6]) cylinder(d1 = screw_clear_d, d2 = screw_head_d + 0.4, h = 1.61);
        }
    }
}

// ---- parts on the axle: local frame, origin on the axle at the table, arm closed
// and released. +X points away from the toy, +Y to the rear.
module swing_arm() {
    g = clamp_ground;
    color(c_arm) difference() {
        union() {
            zcyl(2 * hub_r, g, z_hub1);                                                    // hub
            // hook: flat, rounded tip, chamfered contact edges
            chamfer_slab(g, g + hook_t, hook_edge, false) hull() {
                circle(r = hub_r);
                rrect([-(pivot_offset + hook_reach), -hook_w / 2], [-(pivot_offset - 1.2), hook_w / 2], 4);
            }
            // thumb tab, to the rear when the arm is closed
            translate([0, 0, g]) linear_extrude(hub_h) hull() { circle(r = 4); translate([0, arm_tail]) circle(r = 4); }
            // key
            sector(hub_r - 3.6, hub_r - 0.5, -18, 18, z_hub1 - 0.01, z_hub1 + key_h);
        }
        zcyl(pivot_d + 0.3, g - 1, z_hub1 + key_h + 1);
        hexprism(pivot_head_af + 0.3, g - 1, z_bolt0);                                    // the bolt head, sunk in from below
    }
}

function cam_h(t) = let (r1 = 38 + cam_ramp)
    t < 38 ? 0 :
    t < r1 ? (cam_lift + cam_over) * (t - 38) / cam_ramp :
    t < r1 + 3 ? cam_lift + cam_over :
    t < r1 + 7 ? cam_lift + cam_over - cam_over * (t - r1 - 3) / 4 :
    t < r1 + 39.5 ? cam_lift :
    t < 179 ? cam_lift + 1.3 : 0;

module cam_plate() {
    step = 2;
    color(c_cam) difference() {
        union() {
            rbox([-slot_half + 0.2, -slot_half + 0.2, z_slot0], [slot_half - 0.2, slot_half - 0.2, z_cam0], 1);
            for (seg = [0, 180], i = [0 : step : 180 - step]) {
                h0 = cam_h(i);  h1 = cam_h(i + step);
                if (max(h0, h1) > 0) hull() {
                    rslice(seg + i, cam_r[0], cam_r[1], z_cam0 - 0.01, z_cam0 + max(h0, 0.001));
                    rslice(seg + i + step, cam_r[0], cam_r[1], z_cam0 - 0.01, z_cam0 + max(h1, 0.001));
                }
            }
        }
        zcyl(pivot_hole + 0.2, z_slot0 - 1, z_cam0 + 5);
    }
}

// Lock lever: handle along +X = released.
module lock_lever() {
    r0 = cam_r[0] + 0.2;  r1 = cam_r[1] - 0.2;  slope = (cam_lift + cam_over) / cam_ramp;
    color(c_lever) difference() {
        union() {
            translate([0, 0, z_lever0]) linear_extrude(lever_ring_t) {
                circle(r = slot_half - 0.4);                                                     // ring under the washer
                hull() { circle(r = 4.5); translate([lever_len - 14, 0]) circle(r = 4.5); }      // neck
                hull() { translate([lever_len - 14, 0]) circle(r = 4.5); translate([lever_len - 7, 0]) circle(r = 7); }   // paddle
            }
            for (a = [14, 194]) {
                hull() { rslice(a - 10, r0, r1, z_cam0, z_lever0 + 0.01); rslice(a + 10, r0, r1, z_cam0, z_lever0 + 0.01); }
                hull() { rslice(a + 10, r0, r1, z_cam0, z_lever0 + 0.01); rslice(a + 18, r0, r1, z_cam0 + 8 * slope, z_lever0 + 0.01); }   // lead-in for the ramp
            }
        }
        zcyl(pivot_hole + 0.2, z_cam0 - 1, z_lever0 + lever_ring_t + 1);
    }
}

// ---- poses ---------------------------------------------------------------
function clamp_lift(state) = state == "locked" ? cam_lift : 0;
function clamp_swing(state) = state == "open" ? -arm_open : state == "mid" ? -arm_open / 2 : 0;
function clamp_lever(state) = state == "locked" ? lever_turn : 0;

module arm_placed(state) { translate([pivot_x, clamp_y, clamp_lift(state)]) rotate(clamp_swing(state)) swing_arm(); }
module lever_placed(state) { translate([pivot_x, clamp_y, clamp_lift(state)]) rotate(clamp_lever(state)) lock_lever(); }
module cam_placed() { translate([pivot_x, clamp_y, 0]) cam_plate(); }

swing_arm();
cam_plate();
lock_lever();
