// Sketch-O-Tron CAD — the clamps (docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md, SOT-MECH-007).
//
// One compact screw clamp at each side of the toy, behind the gear covers.
// Every part is printed (PLA or ABS); there is no metal and no spring in it.
//
//   CLAMP FRAME    a C around the toy's side edge. The JAW is under the toy's
//                  back; the frame stands on the table and the toy lies on the
//                  jaw. The SPINE stands beside the toy. The RISER at the top
//                  is only as high as the nut needs: a thin floor, the window
//                  for the nut, and the top beam.
//   NUT            a low square block with the thread, pushed into the window
//                  from the side. It cannot turn; the screw keeps it in.
//                  Tightening presses it UP against the top beam.
//   CLAMP SCREW    thread and hand knob in one piece. Its lower end is a head
//                  with a 45 degree shoulder on a neck, and a domed end face.
//   PRESSURE FOOT  one printed disc that clips onto the screw's head and
//                  presses directly on the toy's front face. Nothing of the
//                  attachment is between the foot and the toy.
//
// The clip of the foot has no springing parts. The head enters a channel from
// the foot's side and reaches a chamber in the middle. The chamber's ledge is
// foot_latch higher than the channel's: the unloaded foot hangs on the head and
// drops behind the channel's ledge, so it cannot slide off. Under load the domed
// end sits in a dish in the floor, so it cannot slide either. Only while the
// foot is held part of the way up (0 .. foot_pass above the loaded position)
// does the head pass the channel: lift the foot a little and push it sideways.
//
// The frame is fastened to the toy by the clamping force. It holds the
// attachment because its SHOULDER (the underside of the riser beside the toy)
// lies over the SIDE RAIL of the main body: the body cannot lift off the toy.
// The side rail is also the side guide at the clamp.
//
// Clamping force loop: screw -> foot -> toy (front face to back) -> jaw ->
// spine -> top beam -> nut -> thread -> screw. The screw is in compression.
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
    // side rail from the ear back to the clamp: side guide, and what the frame's shoulder holds down
    difference() {
        rbox([x_guide, guide_lip[2] - 6, z_face - rail_drop], [x_guide + rail_t, clamp_y + frame_w / 2, deck_top], 1.2);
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
    r = frame_fillet;  w = win_w / 2;
    offset(r = r) offset(r = -2 * r) offset(r = r) {           // fillets in the inner corners, then rounded outer corners
        translate([spine_in, 0]) square([spine_t, zf_top]);                            // spine
        translate([-jaw_in, 0]) square([jaw_in + spine_in + 1, jaw_t]);                // jaw
        difference() {                                                                  // riser: floor, post, top beam
            translate([frame_x0, zf_arm0]) square([-frame_x0 + spine_in + 1, zf_top - zf_arm0]);
            translate([-w, zf_nut0]) square([win_w, win_h]);
        }
        translate([clamp_axis_in + side_clr - 0.25, zf_shoulder]) square([spine_in + 1 - (clamp_axis_in + side_clr - 0.25), zf_arm0 - zf_shoulder + 1]);   // shoulder over the side rail
        difference() {                                                                  // large fillet at the root of the jaw
            translate([spine_in - jaw_fillet, jaw_t - 0.01]) square([jaw_fillet + 1, jaw_fillet]);
            translate([spine_in - jaw_fillet, jaw_t + jaw_fillet]) circle(r = jaw_fillet);
        }
    }
}
module clamp_frame() {
    color(c_frame) difference() {
        rotate([90, 0, 0]) {
            chamfer_slab(-frame_w / 2, 0.01, frame_edge, true) frame2d();
            chamfer_slab(0, frame_w / 2, frame_edge, false) frame2d();
        }
        zcyl(thread_d + 1.0, zf_arm0 - 1, zf_top + 1);          // the screw passes through the riser's floor and top beam
    }
}

// ---- nut: origin on the axis, at its underside ---------------------------------
module nut_block() {
    c = frame_fillet + 0.5;  w = nut_w / 2;  li = thread_lead_in;
    color(c_nut) difference() {
        rotate([90, 0, 0]) translate([0, 0, -nut_y / 2]) linear_extrude(nut_y)
            polygon([[-w + c, 0], [w - c, 0], [w, c], [w, nut_h - c], [w - c, nut_h], [-w + c, nut_h], [-w, nut_h - c], [-w, c]]);
        clamp_thread(-1, nut_h + 1, thread_clr);
        translate([0, 0, -0.01]) cylinder(d1 = thread_d + 2 * thread_clr + 0.6, d2 = thread_d + 2 * thread_clr + 0.6 - 2 * li - 0.02, h = li + 0.01);   // lead-in at both ends
        translate([0, 0, nut_h - li]) cylinder(d1 = thread_d + 2 * thread_clr + 0.6 - 2 * li - 0.02, d2 = thread_d + 2 * thread_clr + 0.6, h = li + 0.01);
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
        intersection() { zcyl(tip_d, 0, head_h + 0.01); translate([0, 0, head_dome_r]) sphere(r = head_dome_r, $fa = 2); }   // head, domed end
        translate([0, 0, head_h]) cylinder(d1 = tip_d, d2 = tip_neck_d, h = head_cone + 0.01);            // 45 degree shoulder
        zcyl(tip_neck_d, head_h + head_cone, z_neck1 + 0.01);                                             // neck
        translate([0, 0, z_neck1]) cylinder(d1 = tip_neck_d, d2 = tip_d, h = head_cone + 0.01);           // back out to the shank
        zcyl(tip_d, z_neck1 + head_cone, z_thread0 + 0.01);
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

// ---- pressure foot: origin on the axis, at its contact face; the entry channel opens to +Y
module pressure_foot() {
    w = tip_d / 2 + foot_clr;  s = tip_neck_d / 2 + foot_clr;  f = foot_floor;
    color(c_foot) difference() {
        union() {
            cylinder(d1 = foot_d - 2.4, d2 = foot_d, h = 1.2);                     // rounded-off contact edge
            zcyl(foot_d, 1.19, foot_h - 0.6);
            translate([0, 0, foot_h - 0.61]) cylinder(d1 = foot_d, d2 = foot_d - 1.2, h = 0.61);
        }
        // chamber for the head: wall, 45 degree ledge, neck hole
        zcyl(2 * w, f, f + foot_hw + 0.01);
        translate([0, 0, f + foot_hw]) cylinder(r1 = w, r2 = s, h = w - s + 0.01);
        zcyl(2 * s, f, foot_h + 1);
        // entry channel: the same section with a lower ledge, out to the rim
        rotate([90, 0, 0]) translate([0, 0, -foot_d]) linear_extrude(foot_d)
            polygon([[-w, f], [w, f], [w, f + foot_hw_pass], [s, f + foot_hw_pass + w - s], [s, foot_h + 1], [-s, foot_h + 1], [-s, f + foot_hw_pass + w - s], [-w, f + foot_hw_pass]]);
        // dish for the domed end
        translate([0, 0, f - foot_dish + head_dome_r]) sphere(r = head_dome_r, $fa = 2);
    }
}

// ---- poses (heights above the table; the axis is at clamp_x, clamp_y) ----------
// "clamped"; "released" = screw fully back; "mid" = released and drawn half way
// out; "off" = drawn clear of the toy. The frame stands on the table in all of them.
function frame_out(state) = state == "off" ? clamp_slide : state == "mid" ? jaw_reach / 2 : 0;
function nut_z(state) = zf_nut0 + (state == "clamped" ? 0.35 : 0);                              // pressed up against the top beam when tight
function screw_z(state) = state == "clamped" ? z_tip_load : z_tip_back;                          // the end of the screw
function screw_turn(state) = 360 * (screw_z(state) - nut_z(state)) / thread_pitch;                // keeps the two threads in mesh
function foot_z(state) = state == "clamped" ? z_face : screw_z(state) - foot_hang - foot_floor;  // contact face of the foot

module frame_at(state) { translate([frame_out(state), 0, 0]) clamp_frame(); }
module nut_at(state) { translate([frame_out(state), 0, nut_z(state)]) nut_block(); }
module screw_at(state) { translate([frame_out(state), 0, screw_z(state)]) rotate(screw_turn(state)) clamp_screw(); }
module foot_at(state) { translate([frame_out(state), 0, foot_z(state)]) pressure_foot(); }

// Puts clamp-frame geometry at the right-hand (s = 1) or left-hand (s = -1) clamp.
// The left clamp is the same parts turned half a turn, not mirrored: the thread stays right-handed.
module at_clamp(s = 1) { translate([s * clamp_x, clamp_y, 0]) rotate(s > 0 ? 0 : 180) children(); }

frame_at("released"); nut_at("released"); screw_at("released"); foot_at("released");
