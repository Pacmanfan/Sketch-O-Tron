// Sketch-O-Tron CAD — the clamps (docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md, SOT-MECH-007).
//
// One compact screw clamp at each side of the toy, behind the gear covers.
// Every part is printed (PLA or ABS); there is no metal and no spring in it.
//
//   CLAMP FRAME    a C around the toy's side edge. The JAW is under the toy's
//                  back; the frame stands on the table and the toy lies on a
//                  PAD on the jaw, inside the ridge that runs round the toy's
//                  back, directly under the foot (on the ridge alone the frame
//                  tilted). The SPINE stands beside the toy. The RISER at the
//                  top is one solid block, riser_h high, with the thread cut
//                  straight into it: there is no separate nut.
//   CLAMP SCREW    thread and hand knob in one piece. Its lower end is a head
//                  with a short LEFT-hand thread on a neck, and a domed end face.
//   LOCK FOOT      a printed foot screwed onto the head that presses directly
//                  on the toy's front face with its 18 mm disc. Its ARM reaches
//                  out over the toy's edge into the notch of the body's side
//                  rail: that is what holds the main body (below). Nothing of
//                  the attachment is between the disc and the toy.
//
// The foot is captive on a thread and has no springing parts. It is screwed on
// past the head's thread (about one turn); the head then spins freely in a
// chamber below the foot's thread and cannot get back through it without being
// screwed out again, in whatever position the clamp is held. The thread is
// left-handed, the clamp screw right-handed: turning the clamp back (the head
// pulling up against the foot's thread) turns it the way that screws the foot
// ON. Under load the domed end sits in a dish in the floor. The arm is short
// enough to turn inside the frame's spine, so the foot is screwed on and off
// inside the frame, as the round foot was.
//
// HOLDING THE MAIN BODY (REQ-CHAT-20261127-001). The body is printed and stays
// as it is. Its side rail has a notch at the clamp (rail_notch long, its floor
// rail_notch_z below the toy's face), made for the round foot to pass through.
// Tightening the screw lowers the lock foot's arm into that notch: its pad
// stops lock_gap above the notch floor and its sides lock_y_clr from the
// notch's ends. So the body cannot lift at the clamp by more than lock_gap, nor
// slide along the toy's side by more than lock_y_clr; the frame's spine, beside
// the rail, keeps it from moving outward. The arm only touches the body when
// the body is pushed: it does not press it down (pressed down behind the front
// shoes, the body would tip up at the front). A lift is resisted by the
// clamping force acting about the disc's inner edge. Backing the screw off
// lifts the arm out of the way, so the frame still slides on and off sideways
// with the toy riding over the jaw's pad. (The frame's shoulder over the rail,
// 2.8 mm above it, was all that held the body before: it did not.)
//
// Clamping force loop: screw -> lock foot's disc -> toy (front face to back) -> jaw ->
// spine -> riser -> thread -> screw. The screw is in compression.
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
// Plan outline of the right-hand shoe (the surface that lies on the toy's front
// frame): the underside of the ear around the knob gear's collar.
module shoe2d() {
    difference() {
        intersection() {
            cover_seat_outline();
            translate([0, 1]) square([x_guide - 0.2, 300]);              // only over the toy
        }
        translate([knob_x, knob_y]) circle(r = journal_d / 2 + journal_clr + 3 - 0.01);   // not on or near the knob
        for (s = cover_snaps) if (s[4] < 0) translate([s[0], s[1]])        // room for the cover's snap tongues
            sector2d(s[2] - skin - snap_barb - 1.2, s[2] + snap_barb + 1.2, s[3] - (snap_w / 2 + 2.5) / s[2] * 180 / PI, s[3] + (snap_w / 2 + 2.5) / s[2] * 180 / PI);
    }
}
// Added to the main body (right side).
module clamp_body_add() {
    // front shoe: flat, broad, chamfered edge; its lower face is the toy's front face
    chamfer_slab(z_face, deck_z + 0.01, contact_edge) shoe2d();
    // side guide under the ear
    rbox([x_guide, guide_lip[1], guide_lip[3]], [x_guide + guide_lip[0], guide_lip[2], deck_z + 0.01], 1.2);
    box([x_guide - 0.25, guide_lip[1] + 1.2, z_face], [x_guide + 1, guide_lip[2] - 1.2, deck_z + 0.01]);
    // side rail from the ear back to the clamp: side guide; its notch takes the lock foot's arm
    difference() {
        rbox([x_guide, guide_lip[2] - 6, z_face - rail_drop], [x_guide + rail_t, rail_end, deck_top], 1.2);
        // lower where the frame crosses it: the body rises with the toy while a jaw's pad passes the ridge
        translate([x_guide - 1, rail_low_y, rail_top_c]) cube([rail_t + 2, rail_end - rail_low_y + 1, deck_top - rail_top_c + 1]);
        // notch for the foot: a released clamp is drawn off sideways with its foot just above the toy's face
        box([x_guide - 1, clamp_y - rail_notch / 2, z_face + rail_notch_z], [x_guide + rail_t + 1, clamp_y + rail_notch / 2, deck_top + 1]);
        // room for the gear cover's snap tongue under the deck
        for (s = cover_snaps) if (s[4] < 0) translate([s[0], s[1], deck_z - snap_reach - 1.0]) linear_extrude(deck_t + snap_reach + 2)
            sector2d(s[2] - skin - snap_barb - 1.2, s[2] + snap_barb + 1.2, s[3] - (snap_w / 2 + 2.5) / s[2] * 180 / PI, s[3] + (snap_w / 2 + 2.5) / s[2] * 180 / PI);
    }
    // the deck stays closed over that relief
    translate([0, 0, deck_z]) linear_extrude(deck_t) intersection() { cover_seat_outline(); translate([x_guide, guide_lip[2] - 6]) square([rail_t, 40]); }
}

// ---- clamp frame -------------------------------------------------------------
// Outline in the plane of the C: 2D x = away from the toy, 2D y = up.
module frame2d() {
    r = frame_fillet;
    offset(r = r) offset(r = -2 * r) offset(r = r) {           // fillets in the inner corners, then rounded outer corners
        translate([spine_in, 0]) square([spine_t, zf_top]);                            // spine
        translate([-jaw_in, 0]) square([jaw_in + spine_in + 1, jaw_t]);                // jaw
        polygon([[clamp_axis_in - pad_x0, jaw_t - 0.01], [clamp_axis_in - pad_x1, jaw_t + jaw_pad_h], [clamp_axis_in - pad_x2, jaw_t + jaw_pad_h], [-jaw_in, jaw_t - 0.01]]);   // pad inside the toy's ridge, ramps on both sides
        translate([frame_x0, zf_arm0]) square([-frame_x0 + spine_in + 1, riser_h]);    // riser: one solid block
        translate([clamp_axis_in + side_clr - 0.25, zf_shoulder]) square([spine_in + 1 - (clamp_axis_in + side_clr - 0.25), zf_arm0 - zf_shoulder + 1]);   // shoulder over the side rail
        difference() {                                                                  // large fillet at the root of the jaw
            translate([spine_in - jaw_fillet, jaw_t - 0.01]) square([jaw_fillet + 1, jaw_fillet]);
            translate([spine_in - jaw_fillet, jaw_t + jaw_fillet]) circle(r = jaw_fillet);
        }
    }
}
// The thread in the riser, with its lead-ins (also used by the thread coupon). z0, z1: the two faces.
module riser_thread(z0, z1) {
    g = thread_clr + thread_clr_lying;  li = thread_lead_in;  d = thread_d + 2 * g + 0.6;
    clamp_thread(z0 - 1, z1 + 1, g);
    translate([0, 0, z0 - 0.01]) cylinder(d1 = d, d2 = d - 2 * li, h = li + 0.01);
    translate([0, 0, z1 - li]) cylinder(d1 = d - 2 * li, d2 = d, h = li + 0.01);
}
module clamp_frame() {
    color(c_frame) difference() {
        rotate([90, 0, 0]) {
            chamfer_slab(-frame_w / 2, 0.01, frame_edge, true) frame2d();
            chamfer_slab(0, frame_w / 2, frame_edge, false) frame2d();
        }
        riser_thread(zf_arm0, zf_top);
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
    color(c_screw) union() {
        intersection() {                                                                                  // head: left-hand thread, domed end
            foot_thread(0, head_len);
            translate([0, 0, head_dome_r]) sphere(r = head_dome_r, $fa = 2);
        }
        translate([0, 0, head_len - 0.01]) cylinder(d1 = tip_d - 2 * foot_depth, d2 = tip_neck_d, h = head_cone + 0.01);   // 45 degree cone to the neck
        zcyl(tip_neck_d, head_len + head_cone - 0.01, z_neck1 + 0.01);                                    // neck
        translate([0, 0, z_neck1]) cylinder(d1 = tip_neck_d, d2 = tip_d, h = (tip_d - tip_neck_d) / 2 + 0.01);   // back out to the shank
        zcyl(tip_d, z_neck1 + (tip_d - tip_neck_d) / 2, z_thread0 + 0.01);
        intersection() {
            clamp_thread(z_thread0, screw_len + 0.5);
            union() {
                translate([0, 0, z_thread0]) cylinder(d1 = thread_minor - 0.2, d2 = thread_d + 0.2, h = thread_depth + 0.2);
                zcyl(thread_d + 1, z_thread0 + thread_depth + 0.19, screw_len + 1);
            }
        }
        translate([0, 0, screw_len - 1.5]) cylinder(d1 = thread_minor, d2 = thread_d + 0.8, h = 1.51);   // blend into the knob
        translate([0, 0, screw_len]) clamp_knob();
    }
}

// ---- lock foot: origin on the axis, at its contact face -----------------------
// The pressure foot of 464bdf8 (18 mm disc, captive left-hand thread, domed seat)
// with an ARM toward the spine. Tightened, the disc presses on the toy's face and
// the arm lies in the notch of the body's side rail: its PAD hangs lock_gap above
// the notch floor (the body cannot lift more than that) and its sides are
// lock_y_clr from the notch's ends (the body cannot slide along the toy's side).
// The arm is short enough to turn inside the frame's spine, so the foot is still
// screwed on and off inside the frame. Print: top face down (the pad stands
// lower than the contact face).
module lock_plan() {
    hull() {
        circle(d = foot_d);
        for (y = [-1, 1]) translate([lock_end - lock_rc, y * (lock_half_w - lock_rc)]) circle(r = lock_rc);
        translate([lock_taper_x, -lock_half_w]) square([0.01, 2 * lock_half_w]);
    }
}
module lock_foot() {
    f = foot_floor;
    color(c_foot) difference() {
        union() {
            cylinder(d1 = foot_d - 2.4, d2 = foot_d, h = 1.2);                                    // contact disc, edge rounded off
            zcyl(foot_d, 1.19, foot_h - 0.6);
            chamfer_slab(lock_relief, foot_h, 0.6, false) lock_plan();                              // disc and arm; the arm clears the toy's edge
            intersection() {                                                                        // pad over the floor of the rail's notch
                chamfer_slab(-lock_drop, foot_h - 0.59, 0.4, true) lock_plan();
                translate([lock_pad_x0, -50, -lock_drop - 1]) cube([50, 100, foot_h + lock_drop + 2]);
            }
        }
        zcyl(foot_bore, f, z_foot_nut + 0.01);                                                     // chamber the head spins in
        foot_thread(z_foot_nut, foot_h + 1, foot_clr);                                             // the foot's thread, left-handed
        translate([0, 0, foot_h - 0.6]) cylinder(d1 = foot_minor, d2 = foot_bore + 0.4, h = 0.61);  // lead-in at the top
        intersection() {                                                                           // dish for the domed end: in the floor only
            translate([0, 0, f - foot_dish + head_dome_r]) sphere(r = head_dome_r, $fa = 2);
            zcyl(foot_bore, f - foot_dish - 0.01, f + 0.01);
        }
    }
}
// The short left-hand thread of the head and of the foot (grow: the foot's clearance).
module foot_thread(z0, z1, grow = 0) { thread(tip_d, foot_pitch, foot_depth, 45, 0.3, z0, z1, grow, true); }

// ---- poses (heights above the table; the axis is at clamp_x, clamp_y) ----------
// "clamped"; "released" = screw fully back; "mid" = released and drawn half way
// out; "off" = drawn clear of the toy. The frame stands on the table in all of them.
function frame_out(state) = state == "off" ? clamp_slide : state == "mid" ? jaw_reach / 2 : 0;
function screw_z(state) = state == "clamped" ? z_tip_load : z_tip_back;                          // the end of the screw
function screw_turn(state) = 360 * screw_z(state) / thread_pitch;                // keeps the two threads in mesh
function foot_z(state) = state == "clamped" ? z_face : screw_z(state) - foot_hang - (foot_floor - foot_dish);  // contact face of the foot (it hangs on the head when not loaded)

module frame_at(state) { translate([frame_out(state), 0, 0]) clamp_frame(); }
module screw_at(state) { translate([frame_out(state), 0, screw_z(state)]) rotate(screw_turn(state)) clamp_screw(); }
module foot_at(state) { translate([frame_out(state), 0, foot_z(state)]) lock_foot(); }

// Puts clamp-frame geometry at the right-hand (s = 1) or left-hand (s = -1) clamp.
// The left clamp is the same parts turned half a turn, not mirrored: the thread stays right-handed.
module at_clamp(s = 1) { translate([s * clamp_x, clamp_y, 0]) rotate(s > 0 ? 0 : 180) children(); }

frame_at("released"); screw_at("released"); foot_at("released");
