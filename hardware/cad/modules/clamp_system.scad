// Sketch-O-Tron CAD — the clamps (docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md, SOT-MECH-007).
//
// One screw clamp at each side of the toy, behind the gear covers. Each is a
// C-clamp around the toy's side edge; every part is printed (PLA or ABS), there
// is no metal and no spring in it.
//
//      shoe strip (fixed, part of the main body)   lies on the toy's front frame
//      side guide (fixed, under the strip)         bears on the toy's side
//      jaw (the lower end of the clamp frame)      reaches under the toy's back
//
//   CLAMP FRAME   one thick printed C: jaw, spine, and at the top a closed
//                 window that holds the nut block. It is not fastened to the
//                 body: it is pushed on from the side, the jaw under the toy
//                 and the upper part over the shoe strip.
//   NUT BLOCK     a square printed block with the thread. It is pushed into
//                 the window from the side and cannot turn; the screw through
//                 it keeps it in. Tightening presses it UP against the top beam.
//   CLAMP SCREW   thread and hand knob in one piece. It goes down through the
//                 top beam and the nut block.
//   PRESSURE PAD  a round pad on the screw's end. The screw's end is slightly
//                 domed and presses on the floor of the pad's socket, so the pad
//                 does not turn with the screw and can tilt a little. It
//                 presses DOWN into a round seat in the shoe strip.
//   RETAINING KEY a printed fork pushed through the pad into a groove of the
//                 screw: it only hangs the pad on the screw.
//
// Clamping force loop: screw -> pad -> shoe strip -> toy (front frame to back)
// -> jaw -> spine -> top beam -> nut block -> thread -> screw. The screw is in
// compression; the pad sits directly above the jaw, so nothing is bent except
// the frame, and nothing of the loop passes through the knob gears, the knobs
// or the CYD mounting.
//
// Stops: turning the screw back, the pad comes up against the nut block (the
// thread is still fully engaged: the screw cannot come out). Turning it in,
// the knob meets the top of the frame.
//
// All parts here are drawn in the clamp's own frame: origin on the screw axis
// at the table, +X away from the toy, Y along the toy's side.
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
module clamp_thread(z0, z1, grow = 0) { thread(thread_d, thread_pitch, thread_depth, thread_flank, thread_root_r, z0, z1, grow); }

// ---- in the main body (right side, body coordinates) -------------------------
// The strip of deck that carries the pad seat, and its neck back to the ear.
module shoe_strip2d() {
    rrect([toy_side - shoe_w, clamp_y - strip_half], [strip_out, clamp_y + strip_half], 1.5);
    translate([toy_side - shoe_w, knob_y + r_cover_knob - 6]) square([shoe_w + side_clr - 0.2, clamp_y - knob_y - r_cover_knob + 6]);
}
// Plan outline of the right-hand shoe (the surface that lies on the toy's front
// frame): the underside of the ear around the knob gear's collar and of the strip.
module shoe2d() {
    difference() {
        intersection() {
            union() { cover_seat_outline(); shoe_strip2d(); }
            translate([0, 1]) square([x_guide - 0.2, 300]);              // only over the toy
        }
        translate([knob_x, knob_y]) circle(r = journal_d / 2 + journal_clr + 3 - 0.01);   // not on or near the knob
        for (s = cover_snaps) if (s[4] < 0) translate([s[0], s[1]])        // room for the cover's snap tongues
            sector2d(s[2] - skin - snap_barb - 1.2, s[2] + snap_barb + 1.2, s[3] - (snap_w / 2 + 2.5) / s[2] * 180 / PI, s[3] + (snap_w / 2 + 2.5) / s[2] * 180 / PI);
    }
}
// Added to the main body (right side).
module clamp_body_add() {
    y0 = clamp_y - strip_half;  y1 = clamp_y + strip_half;
    // front shoe: flat, broad, chamfered edge; its lower face is the toy's front face
    chamfer_slab(z_face, deck_z + 0.01, contact_edge) shoe2d();
    // the deck continues over the strip
    translate([0, 0, deck_z]) linear_extrude(deck_t) shoe_strip2d();
    // side guide under the ear
    rbox([x_guide, guide_lip[1], guide_lip[3]], [x_guide + guide_lip[0], guide_lip[2], deck_z + 0.01], 1.2);
    box([x_guide - 0.25, guide_lip[1] + 1.2, z_face], [x_guide + 1, guide_lip[2] - 1.2, deck_z + 0.01]);
    // side guide at the clamp: the solid part of the strip beside the toy, under the outer half of the pad
    rbox([x_guide, y0, z_face - strip_lip_drop], [strip_out, y1, deck_z + 0.01], 1.5);
    box([x_guide - 0.25, y0 + 1.5, z_face], [x_guide + 1, y1 - 1.5, deck_z + 0.01]);
}
// Cut from the main body (right side): the seat of the pressure pad.
module clamp_body_cut() {
    zcyl(seat_d, z_seat, deck_top + 1, [clamp_x, clamp_y]);
    translate([clamp_x, clamp_y, deck_top - 0.6]) cylinder(d1 = seat_d, d2 = seat_d + 1.4, h = 0.7);
}

// ---- clamp frame -------------------------------------------------------------
// Outline in the plane of the C: 2D x = away from the toy, 2D y = up.
module frame2d() {
    r = frame_fillet;  w = win_w / 2;
    offset(r = r) offset(r = -2 * r) offset(r = r) {           // fillets in the inner corners, then rounded outer corners
        translate([w, 0]) square([spine_t, zf_top]);                                   // spine
        translate([-jaw_in, 0]) square([jaw_in + w + 1, jaw_t]);                       // jaw
        difference() {                                                                  // lower beam, post, top beam
            translate([frame_x0, zf_arm0]) square([-frame_x0 + w + 1, zf_top - zf_arm0]);
            translate([-w, zf_nut0]) square([win_w, win_h]);
        }
        difference() {                                                                  // large fillet at the root of the jaw
            translate([w - jaw_fillet, jaw_t - 0.01]) square([jaw_fillet + 1, jaw_fillet]);
            translate([w - jaw_fillet, jaw_t + jaw_fillet]) circle(r = jaw_fillet);
        }
    }
}
module clamp_frame() {
    color(c_frame) difference() {
        rotate([90, 0, 0]) {
            chamfer_slab(-frame_w / 2, 0.01, frame_edge, true) frame2d();
            chamfer_slab(0, frame_w / 2, frame_edge, false) frame2d();
        }
        zcyl(thread_d + 1.5, zf_beam0 - 1, zf_top + 1);          // the screw passes through the top beam
        zcyl(pad_d + 1.0, zf_arm0 - 1, zf_nut0 + 1);             // the pad draws back into the lower beam
    }
}

// ---- nut block: origin on the axis, at its underside --------------------------
module nut_block() {
    c = frame_fillet + 0.5;  w = nut_w / 2;
    color(c_nut) difference() {
        rotate([90, 0, 0]) translate([0, 0, -nut_y / 2]) linear_extrude(nut_y)
            polygon([[-w + c, 0], [w - c, 0], [w, c], [w, nut_h - c], [w - c, nut_h], [-w + c, nut_h], [-w, nut_h - c], [-w, c]]);
        clamp_thread(-1, nut_h + 1, thread_clr);
        for (z = [-0.01, nut_h - 1.5 + 0.01]) translate([0, 0, z])           // lead-in at both ends
            cylinder(d1 = z < 1 ? thread_d + 2 * thread_clr + 1 : thread_minor, d2 = z < 1 ? thread_minor : thread_d + 2 * thread_clr + 1, h = 1.5);
    }
}

// ---- clamp screw: origin at the end of the screw, knob upward -----------------
module clamp_knob() {
    chamfer_slab(0, clamp_knob_h / 2 + 0.01, 1.2, true) knob2d();
    chamfer_slab(clamp_knob_h / 2, clamp_knob_h, 1.2, false) knob2d();
}
module knob2d() {
    offset(r = 2) offset(r = -2) difference() {
        circle(d = clamp_knob_d);
        for (i = [0 : clamp_knob_grooves - 1]) rotate(i * 360 / clamp_knob_grooves)
            translate([clamp_knob_d / 2 + 0.4 * clamp_knob_groove_r, 0]) circle(r = clamp_knob_groove_r);
    }
}
module clamp_screw() {
    f = 0.4;    // fillet of the key groove
    color(c_screw) union() {
        intersection() { zcyl(tip_d, 0, tip_flange_t); translate([0, 0, 30]) sphere(r = 30, $fa = 2); }   // end flange, slightly domed end
        zcyl(tip_neck_d, tip_flange_t - 0.01, z_groove1 + 0.01);                                         // key groove
        translate([0, 0, tip_flange_t - 0.01]) cylinder(d1 = tip_neck_d + 2 * f, d2 = tip_neck_d, h = f);
        translate([0, 0, z_groove1 - f]) cylinder(d1 = tip_neck_d, d2 = tip_neck_d + 2 * f, h = f + 0.01);
        zcyl(tip_d, z_groove1, z_thread0 + 0.01);                                                         // plain shank
        intersection() {
            clamp_thread(z_thread0, screw_len + 0.5);
            union() {
                translate([0, 0, z_thread0]) cylinder(d1 = thread_minor - 0.2, d2 = thread_d + 0.2, h = thread_depth + 0.2);
                zcyl(thread_d + 1, z_thread0 + thread_depth + 0.19, screw_len + 1);
            }
        }
        translate([0, 0, screw_len - 2]) cylinder(d1 = thread_minor, d2 = thread_d + 1.2, h = 2.01);   // blend into the knob
        translate([0, 0, screw_len]) clamp_knob();
    }
}

// ---- pressure pad and its retaining key: origin on the axis, at the pad's contact face
module pressure_pad() {
    z_slot = pad_floor + pad_socket_h;
    color(c_pad) difference() {
        union() {
            cylinder(d1 = pad_d - 2.4, d2 = pad_d, h = 1.2);                       // rounded-off contact edge
            zcyl(pad_d, 1.19, pad_h - 0.8);
            translate([0, 0, pad_h - 0.81]) cylinder(d1 = pad_d, d2 = pad_d - 1.6, h = 0.81);
        }
        zcyl(tip_d + 0.8, pad_floor, pad_h + 1);                                   // socket for the screw's end
        box([-(key_w / 2 + 0.15), -(tip_d / 2 + 0.6), z_slot], [key_w / 2 + 0.15, pad_d, z_slot + key_slot_h]);   // slot for the key, open to +Y
    }
}
module pad_key() {
    color(c_key) translate([0, 0, pad_floor + pad_socket_h + 0.1]) linear_extrude(key_t) difference() {
        intersection() {
            translate([-key_w / 2, -(tip_d / 2 + 0.4)]) square([key_w, pad_d]);
            circle(d = pad_d - 0.6);
        }
        hull() { circle(d = tip_neck_d + 1.0); translate([0, -pad_d]) circle(d = tip_neck_d + 1.0); }
    }
}

// ---- poses (heights above the table; the axis is at clamp_x, clamp_y) ----------
// "clamped"; "released" = screw fully back, frame standing on the table;
// "mid" = released and drawn half way out; "off" = drawn clear of the toy.
function frame_lift(state) = state == "clamped" ? clamp_free : 0;
function frame_out(state) = state == "off" ? clamp_slide : state == "mid" ? jaw_reach / 2 : 0;
function nut_z(state) = frame_lift(state) + zf_nut0 + (state == "clamped" ? 0.35 : 0);          // pressed up against the top beam when tight
function screw_z(state) = state == "clamped" ? z_seat + pad_floor : zf_nut0 - (pad_h - pad_floor) - 0.3;   // the end of the screw
function screw_turn(state) = 360 * (screw_z(state) - nut_z(state)) / thread_pitch;                // keeps the two threads in mesh

module frame_at(state) { translate([frame_out(state), 0, frame_lift(state)]) clamp_frame(); }
module nut_at(state) { translate([frame_out(state), 0, nut_z(state)]) nut_block(); }
module screw_at(state) { translate([frame_out(state), 0, screw_z(state)]) rotate(screw_turn(state)) clamp_screw(); }
module pad_at(state) { translate([frame_out(state), 0, screw_z(state) - pad_floor]) pressure_pad(); }
module key_at(state) { translate([frame_out(state), 0, screw_z(state) - pad_floor]) pad_key(); }

// Puts clamp-frame geometry at the right-hand (s = 1) or left-hand (s = -1) clamp.
// The left clamp is the same parts turned half a turn, not mirrored: the thread stays right-handed.
module at_clamp(s = 1) { translate([s * clamp_x, clamp_y, 0]) rotate(s > 0 ? 0 : 180) children(); }

frame_at("released"); nut_at("released"); screw_at("released"); pad_at("released"); key_at("released");
