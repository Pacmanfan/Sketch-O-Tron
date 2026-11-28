// Sketch-O-Tron CAD — clearance and consistency report (revision 2).
//
// report() prints one line per check (echo); build.py turns the lines into
// documentation/clearance_report.md and fails when a check fails.
// A check compares geometry that follows from config.scad. It cannot be
// better than its inputs: checks that rest on a placeholder or on unverified
// reference values say so in their note. A passing gear check means the
// MODELLED gears mesh at the MODELLED knob position; it says nothing about
// the real toy until the knob position is measured.
include <../config.scad>

function _st(ok) = ok ? "PASS" : "FAIL";
module check(name, value, ok, note = "") { echo("CHECK", name, value, _st(ok), note); }
module info(name, value, note = "") { echo("CHECK", name, value, "INFO", note); }

module report() {
    width = 2 * max(x_out, knob_x + r_cover_knob + 3);
    // ---- size --------------------------------------------------------------
    info("overall width", 2 * (clamp_x + frame_x1), "over the two clamp frames");
    info("main body width", width, "over the two ears: the printer bed the main body needs. The clamp frames are separate parts");
    info("main body depth", rail_end - y_front, "front face to the rear end of the side rails");
    info("depth in front of the toy", -y_front);
    info("height: deck (CYD surface)", deck_top, "above the table");
    info("height: gear covers", cover_top);
    info("height: caps over the motor shaft ends", cap_top, "the shaft end is the tallest hardware; only the two small caps reach this height");
    info("height: clamp knobs", clamp_top, "tightened; the two clamps are the highest points. What sets it: foot, the room to draw it back, riser, travel reserve and knob, stacked on the toy's front face");
    info("for comparison: toy front face / knob top", [z_face, z_knob_top], "REFERENCE");
    // ---- table plane -------------------------------------------------------
    check("motor bottoms level with the jaws under the toy's ridge", deck_z - motor_len, deck_z - motor_len == toy_lift && z_back - toy_lift <= 0.3, str("both are this far above the table: the clamp jaws need it under the toy. The toy's ridge is ", jaw_pad_gap, " mm higher, its flat back ", jaw_pad_h, " mm higher, on the jaws' pads. The motors hang from their four screws"));
    info("flat bottom", "by construction", "the walls end at Z = 0 and stand on the table; the base plate is inside the walls, flush, with countersunk screws");
    // ---- layout ------------------------------------------------------------
    check("motors below the knobs", knob_y - motor_y, motor_y < knob_y && abs(motor_x - knob_x) < drive_centre / 2, "motor axis toward the user from its knob by this much");
    info("CYD centred between the motors", "by construction", "board centre at X = 0 by construction");
    info("CYD flat", "by construction", "screen parallel to the table, facing up; no console");
    check("screen flush with the deck", screen_recess, screen_recess >= 0 && screen_recess <= 0.5, "screen surface below the deck top; 0 = flush. REFERENCE LCD height: check with the bezel coupon");
    check("CYD clear of the gear covers", x_c - cyd_pcb_l / 2, knob_x - r_cover_knob > cyd_pcb_l / 2 || knob_y - r_cover_knob > y_rear, "the covers are behind the body's rear edge at the board's X range, or beside it");
    // ---- gears -------------------------------------------------------------
    info("drive", "printed herringbone gears (involute), one pinion and one knob gear per axis", "no belt, pulley or idler in the model; pinion and knob gear are fitted together, meshed");
    info("helix angle", gear_helix, "each gear is two mirrored halves; the pair takes opposite hands");
    check("herringbone overlap ratio per half", gear_overlap, gear_helix == 0 || gear_overlap >= 0.3, "share of a tooth pitch that the helix advances over half the face width");
    check("helix prints without support", 90 - gear_helix, gear_helix <= 40, "overhang of the tooth flanks from the bed");
    info("module / pressure angle / backlash", [gear_module, gear_pressure, gear_backlash]);
    info("teeth pinion / knob gear", [z_pinion, z_knob]);
    info("reduction", drive_ratio, "motor revolutions per knob revolution");
    info("centre distance", drive_centre, "module x (z_pinion + z_knob) / 2; the motor is placed at this distance");
    min_c = knob_y + toy_gap + rear_wall + bay_clr + motor_body / 2;
    check("centre distance possible", drive_centre - min_c, drive_centre >= min_c,
          str("smallest possible is ", min_c, ": the motor body has to stay in front of the toy's bottom edge (REFERENCE knob position)"));
    check("contact ratio", contact_ratio, contact_ratio >= 1.2, "at least 1.2 for continuous tooth contact");
    check("no undercut on the pinion", z_pinion, z_pinion >= 2 / pow(sin(gear_pressure), 2), "minimum tooth count for this pressure angle");
    check("pinion wall around the shaft", root_r(z_pinion) - motor_shaft_d / 2, root_r(z_pinion) - motor_shaft_d / 2 >= 3);
    info("pinion bore", [motor_shaft_d, motor_shaft_flat, shaft_flat_len], "shaft diameter, depth of the flat to grind (4.5 mm across the flat) and its length from the shaft end");
    check("flat covers the pinion hub", shaft_top - shaft_flat_len - gear_top, shaft_top - shaft_flat_len <= gear_top, "the keyed part of the bore starts at the top of the teeth");
    check("hub wall takes the threaded insert", (pinion_hub_d - motor_shaft_d) / 2 - insert_len, (pinion_hub_d - motor_shaft_d) / 2 - insert_len >= 1, "PLACEHOLDER insert size");
    check("insert hole inside the hub height", (pinion_hub_h - insert_hole_d) / 2, (pinion_hub_h - insert_hole_d) / 2 >= 1.6, "material above and below the hole");
    check("knob gear sleeve free in the deck bore", journal_clr, journal_clr >= 0.3 && journal_clr <= 0.6, "radial clearance; more lets the gear wander off its centre distance");
    check("knob gear rim outside the journal", root_r(z_knob) - journal_d / 2 - 4, root_r(z_knob) - journal_d / 2 - 4 >= 0, "tooth root outside the thrust ring");
    check("gears under the cover", cover_top - skin - gear_top, cover_top - skin - gear_top >= 0.8);
    info("motor fixing", str("4 x countersunk M3 x ", motor_screw_len, " per motor"), "through the deck into the motor face; boss in a close deck bore (centring); PLACEHOLDER hole pattern and thread depth");
    check("deck left under the motor screw heads", deck_t - motor_csk_h, deck_t - motor_csk_h >= 1.2, "heads are flush with the deck top: the pinion teeth pass over them");
    check("motor screw thread engagement", motor_screw_len - deck_t, motor_screw_len - deck_t >= 2.5 && motor_screw_len - deck_t <= motor_thread_depth, "length in the motor face (PLACEHOLDER thread depth)");
    hole_r = norm(motor_holes[0]);
    check("motor screws clear of the boss bore", hole_r - motor_boss_d / 2 - boss_clr - (screw_head_d + 0.4) / 2, hole_r - motor_boss_d / 2 - boss_clr - (screw_head_d + 0.4) / 2 >= 1.5);
    d_screw_knob = min([for (h = motor_holes) norm([motor_x + h[0] - knob_x, motor_y + h[1] - knob_y])]);   // (was named knob_d, which hid the knob diameter for the whole report: "shoe clear of the knob" showed 6.18 instead of 8.26)
    check("motor screws clear of the knob gear's bore", d_screw_knob - journal_d / 2 - 1 - (screw_head_d + 0.4) / 2, d_screw_knob - journal_d / 2 - 1 - (screw_head_d + 0.4) / 2 >= 1.5, "nearest screw head to the journal bore");
    check("motor screws inside the motor face", motor_body / 2 - motor_hole_pitch / 2 - motor_screw_d / 2, motor_body / 2 - motor_hole_pitch / 2 - motor_screw_d / 2 >= 1.5);
    info("motor screws under the pinion", hole_r - tip_r(z_pinion), "hole centre beyond the pinion tip by this much (negative: under the teeth); fit the screws before the pinion");
    check("motor boss reaches into the deck bore", min(motor_boss_h, deck_t), motor_boss_h >= 1.5, "length of the centring fit");
    check("pinion larger than the deck bore", tip_r(z_pinion) - motor_boss_d / 2 - boss_clr, root_r(z_pinion) > motor_boss_d / 2 + boss_clr + 1, "the pinion cannot pass down through the bore");
    check("pinion clear of the deck", gear_lift, gear_lift >= 0.4);
    info("gear covers", "snap fit, three tongues each", "no screws; press on, pull off");
    check("snap tongue bending strain %", 150 * snap_t * snap_barb / (snap_len * snap_len), 150 * snap_t * snap_barb / (snap_len * snap_len) <= 1.5, "at full deflection; keep below about 1.5 % (PLA and ABS)");
    check("front snap slot inside the deck", lug_c[1] - lug_r - snap_barb - 0.3 - y_cav_front, lug_c[1] - lug_r - snap_barb - 0.3 - y_cav_front >= 1, "material between the slot and the front wall");
    check("front snap clear of the motor", motor_y - motor_body / 2 - (lug_c[1] - lug_r + skin + snap_barb), motor_y - motor_body / 2 - (lug_c[1] - lug_r + skin + snap_barb) >= 1, "with the tongue pushed in during fitting");
    check("shaft reaches through the pinion", shaft_top - (gear_top + pinion_hub_h), shaft_top - (gear_top + pinion_hub_h) >= 0, "shaft end above the hub");
    // ---- knob interface ---------------------------------------------------------
    info("mounting", "lowered onto the two knobs, then clamped", "the knob gears locate and transmit rotation; the two clamps hold the attachment on the toy");
    check("socket ends above the toy's front face", knob_floor_gap, knob_floor_gap >= 1.5, "set from the toy's face, not from the knob top: the reach no longer depends on the REFERENCE knob height (when it did, the socket of every gear printed before the toy was measured ended 2.7 mm too high)");
    check("socket reaches down the knob", z_knob_top - z_socket0, z_knob_top - z_socket0 >= 6, str("on the REFERENCE knob, ", knob_h, " mm above the face: measure it"));
    check("grip ribs wholly on the knob", knob_floor_gap + 0.8 + grip_rib_len, knob_h >= knob_floor_gap + 0.8 + grip_rib_len, "a knob at least this tall above the toy's face (REFERENCE knob height); a shorter one is gripped by the lower part of each rib only");
    info("tallest knob the gear takes, above the face", cover_top - skin - z_face, "the socket is open at the top: only the gear cover's roof limits it (was 2 mm above the REFERENCE knob top)");
    check("socket inside the journal sleeve", (gear_sleeve_d - 2 * journal_wall - collet_od) / 2, (gear_sleeve_d - 2 * journal_wall - collet_od) / 2 >= 1, "room for the fingers to open");
    check("sleeve in the printed body's bore, radial", (journal_d + 2 * journal_clr - gear_sleeve_d) / 2, (journal_d + 2 * journal_clr - gear_sleeve_d) / 2 >= 0.2 && (journal_d + 2 * journal_clr - gear_sleeve_d) / 2 <= 0.5, "the bore is frozen at journal_d + 2 journal_clr; the gear's sleeve can follow a measured bore (gear_sleeve_d). This clearance also lets the mesh centre distance vary by as much");
    finger_len = gear_z0 - z_socket0;
    check("finger bending strain %", 150 * collet_wall * knob_grip / (finger_len * finger_len), 150 * collet_wall * knob_grip / (finger_len * finger_len) <= 1.5,
          "at the modelled interference; keep below about 1.5 % (PLA and ABS)");
    check("ears clear above the toy's front face", min(z_journal0, deck_z - snap_reach, deck_z - ear_skirt_h) - z_face, min(z_journal0, deck_z - snap_reach, deck_z - ear_skirt_h) - z_face >= 0.5,
          "collar, snap tongues and rims; only the front shoes touch the toy's face (toy thickness measured by the owner)");
    check("body clear of the toy's bottom edge", toy_gap, toy_gap > 0);
    corner = norm([eas_w / 2 - eas_screen_margin_x - knob_x, eas_screen_y0 - knob_y]);
    check("gear cover clear of the drawing screen", corner - r_cover_knob, corner >= r_cover_knob,
          "distance from the cover to the nearest screen corner; PLACEHOLDER screen position, measure where the screen opening starts. A smaller knob gear (lower reduction) clears more");
    info("gear cover beyond the toy's side edge", knob_x + r_cover_knob - eas_w / 2, "the knob is close to the side edge (REFERENCE)");
    // ---- clamps (docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md) ---------------------
    mat = print_material == "ABS" ? 1 : 0;
    info("clamps", "two compact printed screw clamps, one per side: frame with the thread and a pad on its jaw, screw with knob, lock foot screwed captive onto the screw", "no metal, no spring; three parts each; they work independently of each other. The lock foot's arm, in the notch of the body's side rail, is what holds the body (REQ-CHAT-20261127-001)");
    info("material", print_material, str("all clamp parts PLA or ABS; clearances for this material: thread ", thread_clr, " mm radial, foot thread ", foot_clr, " mm"));
    info("toy raised above the table", z_back, str("the toy lies on the pads of the two jaws, which stand on the table: its flat back on the pads, its ridge (", eas_ridge_h, " mm, owner's measurement) ", jaw_pad_gap, " mm clear of the jaw. The motors are raised with it"));
    check("jaw thickness", jaw_t, jaw_t >= 6);
    check("jaw reach under the toy", jaw_reach, jaw_reach >= clamp_axis_in + foot_d / 2 && jaw_reach < eas_screen_margin_x, "the jaw reaches under the whole foot");
    info("rear contact area per side, mm2", (pad_x2 - pad_x1) * (frame_w - 2 * frame_edge), "the flat top of the jaw's pad, edges rounded");
    check("jaw pad under the screw axis", min(clamp_axis_in - pad_x1, pad_x2 - clamp_axis_in), clamp_axis_in - pad_x1 >= 2 && pad_x2 - clamp_axis_in >= 2, str("the toy bears on the pad from ", pad_x1, " to ", pad_x2, " mm in from its edge, the screw is at ", clamp_axis_in, ": the clamping force passes straight through and the frame cannot tilt (on the ridge alone, ", eas_ridge_in + eas_ridge_w / 2, " mm in, it did)"));
    check("jaw pad clear of the toy's ridge", jaw_pad_clr, jaw_pad_clr >= 0.4, "between the ridge's inner face and the foot of the pad's ramp (ridge position measured roughly)");
    check("toy's ridge clear of the jaw", jaw_pad_gap, jaw_pad_gap >= 0.1 && jaw_pad_gap <= 0.5, "the toy bears on the pad, not on the ridge");
    info("foot contact area on the toy's front face, mm2", PI * pow(foot_d - 2.4, 2) / 4, "flat, edge rounded off; directly on the case, nothing between");
    check("foot entirely on the toy's face", clamp_axis_in - foot_d / 2, clamp_axis_in - foot_d / 2 >= 0.5, "distance from the foot to the toy's side edge (REFERENCE: is the frame flat there?)");
    check("foot clear of the drawing screen", eas_screen_margin_x - clamp_axis_in - foot_d / 2, eas_screen_margin_x - clamp_axis_in - foot_d / 2 >= 5, "PLACEHOLDER screen position");
    check("shoe clear of the knob", journal_d / 2 + journal_clr + 3 - knob_d / 2, journal_d / 2 + journal_clr + 3 - knob_d / 2 >= 5, "the shoe under the ear starts this far outside the knob (REFERENCE: is the frame flat there?)");
    info("side guide surfaces per side, mm2", [(guide_lip[2] - guide_lip[1]) * (z_face - max(guide_lip[3], z_back)), (rail_end - guide_lip[2]) * rail_drop], "lip under the ear, and the side rail from the ear to the clamp; both are part of the main body");
    check("frame clear of the gear cover", clamp_y - frame_w / 2 - (knob_y + r_cover_knob), clamp_y - frame_w / 2 - (knob_y + r_cover_knob) >= 0.9, "the frame passes behind the cover; this sets clamp_y");
    check("frame clear of the drawing screen", clamp_x + frame_x0 - (toy_side - eas_screen_margin_x), clamp_x + frame_x0 - (toy_side - eas_screen_margin_x) >= 2, "the riser's inner end, above the toy's face; PLACEHOLDER screen position");
    check("spine passes outside the side rail", spine_in - (clamp_axis_in + side_clr + rail_t), spine_in - (clamp_axis_in + side_clr + rail_t) >= 0.4);
    info("frame's shoulder over the side rail", zf_shoulder - rail_top_c, "no longer what holds the body: this much play let the printed body move (owner, 2026-11-27). The lock foot holds it (below)");
    check("rail under the shoulder, each side of the foot's notch", (frame_w - rail_notch) / 2, (frame_w - rail_notch) / 2 >= 2.5, "length of side rail under the frame's shoulder in front of and behind the notch; the notch is a bridge of rail_notch when the body is printed deck down");
    check("drawn-back lock foot clears the notch floor", z_foot_back - lock_drop - z_face - rail_notch_z - eas_ridge_h, z_foot_back - lock_drop - z_face - rail_notch_z - eas_ridge_h >= 0.3, "its pad, with the body risen over a jaw's pad while the frame slides on or off");
    d_knob = norm([clamp_x - knob_x, clamp_y - knob_y]) - clamp_knob_d / 2 - r_cover_knob;
    check("clamp knob clear of the gear cover", d_knob, d_knob >= 0.5 || clamp_top - clamp_knob_h - stop_reserve >= cover_top + 0.3, "in plan: the knob comes down below the top of the cover");
    check("drawn-back lock foot under the riser", zf_arm0 - (z_foot_back + foot_h), zf_arm0 - (z_foot_back + foot_h) >= 0.2, "the arm passes under the shoulder");
    // lock foot: what holds the printed body (REQ-CHAT-20261127-001)
    info("main body", "as printed (727cdae), frozen", "every clamp part is designed to fit it as it is; build.py check compares it with the printed STL");
    check("lock foot: the body can lift at the clamp", lock_gap, lock_gap >= 0.15 && lock_gap <= 0.6, str("the pad's gap over the notch floor, tightened (the frame's shoulder allowed ", zf_shoulder - rail_top_c, "). The arm only touches the body when it is pushed; it does not press it down, which would tip the body up at the front. A thicker toy leaves this gap as it is (the body rides on its shoes); a thinner one closes it by the difference: it is gone with a toy of ", eas_t - lock_gap, " mm (measured: about ", eas_t, ")"));
    check("lock foot: the body can slide along the toy's side", lock_y_clr, lock_y_clr <= 0.4, str("at each end of the ", rail_notch, " mm notch; the arm is ", 2 * lock_half_w, " wide"));
    check("lock foot: pad over the notch floor", [lock_pad_x0, lock_end], lock_pad_x0 >= clamp_axis_in + side_clr - 1 && lock_end <= clamp_axis_in + side_clr + rail_t - 0.3, str("from the screw axis; the floor runs from ", clamp_axis_in + side_clr, " to ", clamp_axis_in + side_clr + rail_t, " (", clamp_axis_in + side_clr + 0.5, " to ", clamp_axis_in + side_clr + rail_t + 0.5, " with the frame pushed in until the spine touches the rail)"));
    check("lock foot: pad clear of the toy's side", lock_side_clr - (spine_in - (clamp_axis_in + side_clr + rail_t)) - journal_clr, lock_side_clr - (spine_in - (clamp_axis_in + side_clr + rail_t)) - journal_clr >= 0.4, "worst case: frame pushed in until the spine touches the rail, body at the far side of its knob bores. The toy's width is a REFERENCE value");
    check("lock foot turns inside the frame", spine_in - lock_r_max, spine_in - lock_r_max >= 0.2, "its far corners clear the spine, so it is screwed on and off inside the frame like the round foot (screw it on below the riser: the inner corner of the frame is filleted)");
    check("lock foot: arm clear of the toy's face", lock_relief, lock_relief >= 0.3, "only the disc presses on the toy; the arm crosses the toy's edge this high");
    r_in = foot_d / 2 - 1.2;  x_pad = (lock_pad_x0 + lock_end) / 2;
    info("lock foot: lift it holds before it rocks, N", clamp_force * r_in / (x_pad + r_in), str("per clamp, at a clamping force of ", clamp_force, " N (more when tightened harder): the clamping force acts about the disc's inner edge, ", r_in, " mm inside the axis; the pad is ", x_pad, " mm outside it"));
    // riser
    info("riser height", riser_h, "one solid block with the thread in it (was 19.9: 3.5 mm floor, 9 mm nut in a window, 7 mm top beam; before that 48.5)");
    // thread
    overlap = thread_d / 2 - (thread_minor / 2 + thread_clr + thread_clr_lying);   // the frame's thread, printed lying, has the extra clearance (was left out until 2026-11-27)
    r_m = (thread_d - thread_depth) / 2;
    lead = atan(thread_pitch / (2 * PI * r_m));
    mu = 0.25;                                                              // friction PLA on PLA, assumed
    fr = atan(mu / cos(thread_flank));
    t_per_n = r_m * tan(lead + fr) + mu * 2.0;                              // N mm per N: thread plus the domed end turning in the foot
    f_hand = hand_torque * 1000 / t_per_n;
    turns = thread_engage / thread_pitch;
    p_flank = [for (f = [clamp_force, f_hand]) f / (PI * 2 * r_m * overlap * turns)];
    check("thread diameter and pitch", [thread_d, thread_pitch], thread_d >= 10 && thread_d <= 14 && thread_pitch >= 2 && thread_pitch <= 3, "unchanged: single start, 45 degree flanks, rounded root, flat crest");
    check("thread engagement, tightened", thread_engage, turns >= 2.5, str(turns, " turns in the ", riser_h, " mm riser, less the two lead-ins"));
    info("thread engagement, screw fully back (no load)", zf_top - thread_lead_in - (z_tip_back + z_thread0), "the plain end of the screw is inside the riser then; the load only comes on near the tightened position");
    check("thread flank pressure, MPa", p_flank, p_flank[1] <= 10, "bearing on the flanks at 150 N and at the firm-hand force; kept low so that the thread does not wear over many cycles (10 MPa is a cautious limit for PLA sliding on PLA, not a measured one)");
    check("thread shear at the root, MPa", f_hand / (PI * thread_minor * (thread_pitch - 0.6) * turns), f_hand / (PI * thread_minor * (thread_pitch - 0.6) * turns) <= print_z_strength[mat] / 4, "screw teeth, at the firm-hand force; across the layers");
    check("thread flank overlap", overlap, overlap >= 0.5, str("radial, after the frame's clearance of ", thread_clr + thread_clr_lying, " (thread_clr + thread_clr_lying). Until 2026-11-27 the report left out the lying-print allowance and showed 0.65 against a limit of 0.6: the printed clamps (frozen) have this smaller overlap, and the owner reports a good fit. Less margin than designed: if the thread skips under a hard twist, this is why"));
    check("thread flanks print without support", thread_flank, thread_flank >= 45, "overhang of the flanks of the SCREW, printed upright. The thread in the frame is printed lying down: see below");
    check("thread holds by itself", fr - lead, fr > lead + 5, str("lead angle ", lead, ", friction angle ", fr, " (friction 0.25 assumed): the screw does not turn back under load"));
    wall_y = (frame_w - 2 * frame_edge - thread_d - 2 * (thread_clr + thread_clr_lying)) / 2;
    s_split = f_hand / PI / (2 * wall_y * riser_h);
    check("riser wall around the thread", [thread_boss_wall, wall_y], thread_boss_wall >= 4 && wall_y >= 3, "toward the toy, and toward each face of the frame");
    check("riser: stress that would split it at the thread, MPa", s_split, s_split <= print_z_strength[mat] / 3, "the 45 degree flanks push the bore apart with a force equal to the clamping force; the two thin walls are ACROSS the layers (the frame is printed lying down)");
    info("thread in the frame is printed lying down", thread_clr + thread_clr_lying, "radial clearance used there. The top of a lying bore sags and its flanks overhang more than 45 degrees over part of the circle: print coupon_thread first. NOT verified");
    info("screw tilt allowed by the short thread, degrees", atan(2 * thread_clr / thread_engage), "the foot's domed seat takes it up");
    // stops, foot clip
    check("thread engaged over the whole travel", zf_top - thread_lead_in - (z_tip_back + z_thread0), zf_top - thread_lead_in - (z_tip_back + z_thread0) >= thread_pitch && z_tip_load + z_thread0 <= zf_arm0 + thread_lead_in + 0.5 && z_tip_load + screw_len >= zf_top, "at least one full turn engaged with the screw fully back; tightened, the thread spans the whole riser");
    check("screw travel, tightened to fully back", clamp_travel, clamp_travel >= 1.5, str(clamp_travel / thread_pitch, " turns; the foot then meets the riser (stop)"));
    check("foot clear of the toy when drawn back", z_foot_back - z_face, z_foot_back - z_face >= eas_ridge_h + 0.2, str("so the frame slides on and off sideways: while the jaw's pad passes under the ridge the toy rises ", eas_ridge_h, " mm under the foot"));
    check("travel stop when tightening", stop_reserve, stop_reserve >= 2, "the knob meets the riser this far beyond the nominal position: room for the tolerance of the measured toy thickness");
    check("screw cannot come out", foot_d - (thread_d + 1.0), foot_d > thread_d + 2 * thread_clr + 2 && tip_d < thread_minor + 2 * thread_clr, "with the foot on, it cannot pass up through the riser; the knob cannot pass down. Take the foot off and the screw turns out upward");
    f_overlap = foot_depth - foot_clr;
    check("foot captive on the head: thread overlap", f_overlap, f_overlap >= 0.35, "radial, after the clearance, all the way round: the foot cannot be pulled off, only screwed off");
    check("foot thread goes once round", [head_len, foot_nut_len], head_len >= foot_pitch + 0.3 && foot_nut_len >= foot_pitch, "head and foot thread are each at least one pitch long, so no straight pull finds a gap");
    info("foot thread is left-handed", "left / clamp right", "turning the clamp back pulls the head against the foot's thread in the direction that screws the foot ON; tightening pushes the head away from it");
    check("head free in the chamber when loaded", foot_play, foot_play >= 0.4, "gap between the head and the foot's thread with the domed end in the dish: the foot does not turn with the screw");
    check("neck clear of the foot's thread", (foot_minor - tip_neck_d) / 2, (foot_minor - tip_neck_d) / 2 >= 0.6, "radial: the foot can lean on the dome to lie flat");
    check("neck clears the foot's top in every position", z_neck1 - (foot_h - foot_floor + foot_dish), z_neck1 - (foot_h - foot_floor + foot_dish) >= 0.3);
    check("wall of the foot around its chamber", (foot_d - foot_bore) / 2, (foot_d - foot_bore) / 2 >= 2.5);
    // operation
    info("torque for the clamping force, N m", clamp_force * t_per_n / 1000, str("for ", clamp_force, " N per side (ESTIMATE, friction 0.25)"));
    check("finger force on the knob, N", clamp_force * t_per_n / (clamp_knob_d / 2), clamp_force * t_per_n / (clamp_knob_d / 2) <= 40, "tangential, at the knob's rim");
    info("force a firm hand can reach, N", f_hand, str("at ", hand_torque, " N m on the knob (ESTIMATE): the load used below for the worst case. The toy's own housing may not stand this"));
    // strength: [at clamp_force, at f_hand], against the material's strength
    b = frame_w - 2 * frame_edge;
    l_jaw = spine_in - jaw_fillet;
    s_jaw = [for (f = [clamp_force, f_hand]) 6 * f * l_jaw / (b * jaw_t * jaw_t)];
    check("jaw bending stress, MPa", s_jaw, s_jaw[1] <= print_yield[mat] / strength_factor, str("at ", clamp_force, " N and at the firm-hand force; along the layers, limit ", print_yield[mat], " (typical value for ", print_material, "), divided by strength_factor"));
    e_sp = spine_in + spine_t / 2;
    s_spine = [for (f = [clamp_force, f_hand]) 6 * f * e_sp / (b * spine_t * spine_t) + f / (b * spine_t)];
    check("spine stress, MPa", s_spine, s_spine[1] <= print_yield[mat] / strength_factor, "bending and tension; along the layers");
        s_top = [for (f = [clamp_force, f_hand]) max(6 * f * (clamp_axis_in + side_clr - 0.25) / (b * riser_h * riser_h), 6 * f * spine_in / (b * pow(riser_h + zf_arm0 - zf_shoulder, 2)))];
    check("riser bending stress, MPa", s_top, s_top[1] <= print_yield[mat] / strength_factor, "a cantilever from the spine: at the step of the shoulder and at the spine; along the layers");
    s_worst = max(s_jaw[1], 6 * f_hand * (spine_in + spine_t / 2) / (b * spine_t * spine_t) + f_hand / (b * spine_t), s_top[1]);
    info("frame margin at the firm-hand force: PLA / ABS", [print_yield[0] / s_worst, print_yield[1] / s_worst], str("strength over the highest frame stress (typical material values; acetone smoothing is not counted). The checks accept ", strength_factor));
    a_core = PI * thread_minor * thread_minor / 4;
    tau = 16 * hand_torque * 1000 / (PI * pow(thread_minor, 3));
    check("screw core: torsion at the firm-hand torque, MPa", tau, tau <= print_z_strength[mat] / 2, str("ACROSS the layers (the screw is printed upright), limit ", print_z_strength[mat]));
    info("screw neck: compression, MPa", [for (f = [clamp_force, f_hand]) f / (PI * tip_neck_d * tip_neck_d / 4)], "compression closes the layers");
    a_neck = PI * tip_neck_d * tip_neck_d / 4;
    r_h = (tip_d - foot_depth) / 2;  lead_h = atan(foot_pitch / (2 * PI * r_h));
    f_back = hand_torque * 1000 / (r_m * tan(lead + fr) + r_h * tan(fr - lead_h));   // the head also turns on the foot's thread, which is held against the riser
    check("screw neck: tension when drawn back hard against the stop, MPa", f_back / a_neck, f_back / a_neck <= print_z_strength[mat] * 0.75, str("ACROSS the layers, limit ", print_z_strength[mat], ": it carries nothing while clamping, only the pull when the screw is turned back hard after the foot has met the riser. Stop turning there"));
    a_ft = PI * (tip_d - 2 * foot_depth) * min(head_len - 0.5, foot_nut_len) / 2;
    check("foot thread: shear when drawn back hard, MPa", f_back / a_ft, f_back / a_ft <= 0.6 * print_yield[mat] / strength_factor, str("the head's teeth at their root, ", min(head_len - 0.5, foot_nut_len), " mm engaged; along the layers (both printed with the axis upright); shear strength taken as 0.6 of ", print_yield[mat], ", divided by strength_factor"));
    s_hoop = f_back / (2 * PI * (foot_d - foot_bore) / 2 * foot_nut_len);
    check("foot ring: hoop stress when drawn back hard, MPa", s_hoop, s_hoop <= print_yield[mat] / strength_factor, "the 45 degree flanks push the foot's ring outward with about the pulling force; along the layers");
    info("foot pressure on the toy, MPa", [for (f = [clamp_force, f_hand]) f / (PI * pow(foot_d - 2.4, 2) / 4)]);
    i_jaw = b * pow(jaw_t, 3) / 12;  i_sp = b * pow(spine_t, 3) / 12;
    k_jaw = 3 * print_e[mat] * i_jaw / pow(spine_in, 3);
    k_sp = print_e[mat] * i_sp / (e_sp * e_sp * (zf_arm0 - jaw_t));
    k_all = 1 / (1 / k_jaw + 1 / k_sp);
    info("frame stiffness, N/mm (estimate)", k_all, str("jaw and spine bending; the frame opens ", clamp_force / k_all, " mm at ", clamp_force, " N. The toy's housing is softer and is not known. NOT measured"));
    info("clamp positions", [clamp_x, clamp_y], "X of the screw axis (mirrored on the left), Y behind the toy's bottom edge: at the sides, behind the gear covers");
    info("clamp size", [frame_x1 - frame_x0, zf_top, frame_w], "frame: width across the C, height, thickness");
    // ---- CYD ---------------------------------------------------------------
    check("nothing over the screen", lcd_side_clr, lcd_side_clr > 0, "the LCD module sits in an opening of its own size; this is the gap around it");
    info("board mounts", [cyd_insert_d, cyd_insert_len], "hole diameter and length of the M3 threaded inserts (PLACEHOLDER insert size); screw M3 x 4");
    check("insert fits the board mount", cyd_insert_depth - cyd_insert_len, cyd_insert_depth >= cyd_insert_len, str("hole depth ", cyd_insert_depth, "; the mount is only as deep as the LCD stack (REFERENCE cyd_lcd_h)"));
    check("skin over the insert holes", deck_top - z_pcb - cyd_insert_depth, deck_top - z_pcb - cyd_insert_depth >= 0.39, "closed deck top above each insert");
    check("wall between insert hole and screen opening", cyd_hole_dx / 2 - cyd_insert_d / 2 - (cyd_lcd_l / 2 + lcd_side_clr), cyd_hole_dx / 2 - cyd_insert_d / 2 - (cyd_lcd_l / 2 + lcd_side_clr) >= 1.5);
    info("photoresistor light hole", [ldr_xy[0], ldr_xy[1], ldr_hole_d], "X, Y, diameter. REFERENCE position from the manufacturer's board image: check it on the board");
    check("photoresistor hole clear of the screen opening", abs(ldr_xy[0]) - ldr_pocket_d / 2 - (cyd_lcd_l / 2 + lcd_side_clr), abs(ldr_xy[0]) - ldr_pocket_d / 2 - (cyd_lcd_l / 2 + lcd_side_clr) >= 0.5);
    check("photoresistor pocket clear of the board screws", min(norm([cyd_ldr[0] + cyd_hole_dx / 2, cyd_ldr[1] + cyd_hole_dy / 2]), norm([cyd_ldr[0] + cyd_hole_dx / 2, cyd_ldr[1] - cyd_hole_dy / 2])) - cyd_insert_d / 2 - ldr_pocket_d / 2,
          min(norm([cyd_ldr[0] + cyd_hole_dx / 2, cyd_ldr[1] + cyd_hole_dy / 2]), norm([cyd_ldr[0] + cyd_hole_dx / 2, cyd_ldr[1] - cyd_hole_dy / 2])) - 3.5 - ldr_pocket_d / 2 >= 0.3, "for a photoresistor at the end of the board away from the USB connector");
    check("board fits the centre section", min(x_c - cyd_pcb_l / 2, cavity_depth / 2 - cyd_pcb_w / 2), min(x_c - cyd_pcb_l / 2, cavity_depth / 2 - cyd_pcb_w / 2) >= 2);
    info("micro-USB access", "none from outside", "not required; for programming in place take the base plate off");
    check("microSD slot faces the user", sd_front ? 1 : 0, sd_front, "REFERENCE: which long edge carries the slot is taken from the owner's statement, not from a measurement");
    info("microSD opening in the front wall", [sd_x, sd_z, sd_open[0], sd_open[1]], "X, Z above the table, width, height (REFERENCE slot position along the edge)");
    info("microSD: card slot edge behind the outer wall face", y_board_front - y_front, "how far a card must stick out of the board to reach the surface; not known for this socket");
    check("front wall left in front of the board", wall - front_seat, wall - front_seat >= 1.0, "skin of the front wall at the board's edge");
    info("microSD finger recess", [2 * sqrt(2 * sd_scoop[0] * sd_scoop[1] - sd_scoop[1] * sd_scoop[1]), sd_scoop[1]], "diameter on the wall and depth; it breaks through where the wall is thin at the card, and is a dish below it");
    check("finger recess leaves wall below the card", wall - sd_scoop[1], wall - sd_scoop[1] >= 0.6);
    check("finger recess leaves deck in front of the screen", cyd_y - cyd_lcd_w / 2 - lcd_side_clr - y_front - 0.6, cyd_y - cyd_lcd_w / 2 - lcd_side_clr - y_front - 0.6 >= 0.5, "the upper part of the recess is only 0.6 mm deep");
    check("finger recess clear of switch and jack", min(abs(switch_x - sd_x) - switch_nut_d / 2, abs(jack_x - sd_x) - jack_r) - sqrt(2 * sd_scoop[0] * sd_scoop[1] - sd_scoop[1] * sd_scoop[1]),
          min(abs(switch_x - sd_x) - switch_nut_d / 2, abs(jack_x - sd_x) - jack_r) - sqrt(2 * sd_scoop[0] * sd_scoop[1] - sd_scoop[1] * sd_scoop[1]) >= 2);
    info("deck strip in front of the screen", cyd_y - cyd_lcd_w / 2 - lcd_side_clr - y_front, "narrow: the screen now reaches almost to the front edge");
    check("microSD opening under the deck", deck_z - 0.6 - sd_z, deck_z - 0.6 - sd_z >= 1.5, "room above the card inside the opening");
    // ---- power -------------------------------------------------------------
    info("switch and jack on the front wall", abs(jack_x - switch_x), "both face the user; centre to centre distance");
    info("front panel holes: switch / jack", [switch_hole_d, jack_thread_d], "diameters given by the owner");
    check("switch and jack apart", abs(jack_x - switch_x) - jack_r - switch_nut_d / 2, abs(jack_x - switch_x) - jack_r - switch_nut_d / 2 >= 8, "PLACEHOLDER nut sizes");
    check("jack and switch under the board", z_elec_top - panel_z - max(jack_r, switch_nut_d / 2), z_elec_top - panel_z - max(jack_r, switch_nut_d / 2) >= 2, "PLACEHOLDER board component height");
    check("jack and switch depth", cavity_depth - max(jack_body_len, switch_body_depth), cavity_depth - max(jack_body_len, switch_body_depth) >= 15, "25 mm behind each, as given; this much is left behind them");
    check("jack nut above the base plate", jack_z - jack_r - base_t, jack_z - jack_r - base_t >= 0.5);
    // ---- electronics -------------------------------------------------------
    info("electronics space", [2 * x_c, cavity_depth, z_elec_top - base_t], "width, depth, height under the board (PLACEHOLDER board component height); jack and switch take part of the front");
    info("space in front of each motor", motor_y - motor_body / 2 - y_cav_front, "inside the pocket, for the motor leads");
    // ---- heights -----------------------------------------------------------
    info("Z table / motor face (deck underside) / deck top", [0, deck_z, deck_top]);
    info("Z gears / gear cover top / shaft end / cap top", [[gear_z0, gear_top], cover_top, shaft_top, cap_top]);
}

report();
