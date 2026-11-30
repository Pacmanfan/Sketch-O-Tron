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
// Rows of the fit table and the force table (REQ-CHAT-20261128-001): build.py writes them into clearance_report.md.
module fit(group, name, value, note = "") { echo("FIT", group, name, value, note); }
module force(name, value, note = "") { echo("FORCE", name, value, note); }

// ---- gear cover, revision 3 (REQ-CHAT-20261129-003) -------------------------------------------------------------
// Its outline is a hull of circles: the support function and the distance from a point outside it are exact.
function cover_circles() = concat([[knob_x, knob_y, r_cover_knob], [motor_x, motor_y, r_cover_pinion], [lug_c[0], lug_c[1], cover_lug_r]],
    [for (s = cover_snaps) if (s[4] < 0) [s[0] + cover_lobe_c * cos(s[3]), s[1] + cover_lobe_c * sin(s[3]), cover_lobe_r]]);
function cover_support(a) = max([for (c = cover_circles()) c[0] * cos(a) + c[1] * sin(a) + c[2]]);
function cover_dist(p) = max([for (a = [0 : 0.25 : 359.75]) p[0] * cos(a) + p[1] * sin(a) - cover_support(a)]);
// A tongue as a cantilever from the roof to its barb's tip, thickness tongue_t(z) plus the root fillet; unit-load
// method, numerically. Returns [force to bend it cover_barb + cover_tongue_clr at the barb, N; largest bending stress, MPa].
function vsum(v, i = 0) = i < len(v) ? v[i] + vsum(v, i + 1) : 0;
function tongue_h(z) = tongue_t(z) + (z > cover_ceiling - cover_root_r ? cover_root_r - sqrt(max(0, pow(cover_root_r, 2) - pow(z - (cover_ceiling - cover_root_r), 2))) : 0);
function tongue_bend(w, e) = let(L = cover_ceiling - cover_barb_z, N = 300, xs = [for (i = [0 : N - 1]) (i + 0.5) * L / N],
    I = vsum([for (x = xs) pow(L - x, 2) / pow(tongue_h(cover_ceiling - x), 3)]) * L / N, y = cover_barb + cover_tongue_clr,
    P = y * e * w / (12 * I)) [P, max([for (x = xs) 6 * P * (L - x) / (w * pow(tongue_h(cover_ceiling - x), 2))])];
function slot_half(s) = (snap_w + 1.2) / 2 / s[2] * 180 / PI;    // half the angle of a printed slot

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
    info("gear covers", "snap fit, three tongues each (revision 3: flat, tapered, inside the wall)", "no screws; press on, pull off");
    // gear cover tongues (REQ-CHAT-20261128-001, REQ-CHAT-20261129-003)
    matc = print_material == "ABS" ? 1 : 0;
    bend_k = tongue_bend(2 * cover_tongue_hw[0], print_e[matc]);
    old_s = 1.5 * print_e[matc] * 1.4 * 0.85 / pow(gear_top + 1 - (deck_z - 0.85), 2);   // the covers of REQ-CHAT-20261128-001, which broke
    check("cover tongue: stress across the print layers at full bend, MPa", bend_k[1], bend_k[1] <= print_z_strength[matc] / strength_factor,
          str("a tongue is printed standing, so bending it pulls the layers apart; root fillet modelled. Limit for ", print_material, ": ", print_z_strength[matc] / strength_factor, " (typical strength across the layers / strength_factor). The covers of REQ-CHAT-20261128-001 reached about ", old_s, " at a sharp corner, and they broke"));
    check("cover tongues hold the cover in every direction", cover_tongue_clr, cover_tongue_clr <= 0.1, "each tongue lies this close to the slot edge its barb hooks under, and the front tongue's barb faces the other way from the two rear ones: before, all three had 1.5 mm of room toward the back and the cover slid off its barbs");
    flex_room = min([for (s = cover_snaps) sqrt(pow(slot_r(s)[1], 2) - pow(tongue_hw(s), 2)) - (tongue_r0(s) + tongue_t(deck_top))]);
    check("cover tongue room to flex in the slot", flex_room, flex_room >= cover_barb + cover_tongue_clr + 0.3, "outward, behind each tongue at its corners, in the printed body's slot");
    end_room = min([for (s = cover_snaps) tongue_r0(s) * tan(slot_half(s)) - tongue_hw(s)]);
    check("cover tongues clear of the slots' ends", end_room, end_room >= 0.05, "at the tongue's inner corners; the barbs are trimmed to the slot's angle");
    wall_room = min((cover_lobe_r - cover_wall) - norm(tongue_corner(cover_snaps[0]) - [cover_lobe_c, 0]), cover_lug_r - cover_wall - norm(tongue_corner(cover_snaps[2])));
    check("cover tongues inside the cover's wall", wall_room, wall_room >= 0.4, "least gap from a tongue's root to the wall around it: the outside of the cover has no windows");
    check("cover tongues end above the body's relief", cover_tip_z - (deck_z - snap_reach - 1.0), cover_tip_z - (deck_z - snap_reach - 1.0) >= 0.4, "the printed body's relief for the tongues under its side rail and shoe");
    seat_room = min(r_cover_knob + 3 - (cover_lobe_c + cover_lobe_r), lug_r + 3 - cover_lug_r);
    check("gear cover inside the deck's edge", seat_room, seat_room >= 0.3, "its lobes, against the printed deck around the cover (cut 3 mm outside the body's cover outline)");
    shell = cover_round - norm([cover_wall + cover_inner_r - cover_round, (cover_ceiling - cover_inner_r) - (cover_top - cover_round)]) - cover_inner_r;
    check("gear cover shell under its rounded edge", shell, shell >= 1.2, "thinnest point between the outer round and the inside corner");
    check("cap clear of the shaft end", cap_pocket_top - shaft_top, cap_pocket_top - shaft_top >= 0.8);
    check("cap's hollow clear of the pinion's hub: radial, above", [cap_bore_r - pinion_hub_d / 2, cap_bore_top - (gear_top + pinion_hub_h)], cap_bore_r - pinion_hub_d / 2 >= 0.5 && cap_bore_top - (gear_top + pinion_hub_h) >= 0.5);
    cap_wall = cap_sphere_z + sqrt(pow(cap_dome_R, 2) - pow(cap_pocket_r, 2)) - cap_pocket_top;
    check("cap's round top over its hollow", cap_wall, cap_wall >= 1.2, "above the edge of the flat over the shaft end");
    check("cap: straight cylinder below its round top", cap_blend_z - cover_top, cap_blend_z - cover_top >= 1.5, "the round top is never wider than the cylinder");
    check("cap: spigot held in the cover, straight length", cap_spigot_len - cap_hole_ch, cap_spigot_len - cap_hole_ch >= skin, "below the countersink, through the roof and the collar: at least the 2 mm of the first caps (REQ-CHAT-20261129-004)");
    check("cap: body seated on the cover's roof", cap_cyl_r - (cap_hole_d / 2 + cap_hole_ch), cap_cyl_r - (cap_hole_d / 2 + cap_hole_ch) >= 0.8, "width of the ring under the body outside the countersink: the shoulder that stops the cap");
    check("cap: ledge under the body when printed standing", cap_cyl_r - cap_spigot_r - cap_hole_ch, cap_cyl_r - cap_spigot_r - cap_hole_ch <= 1.5, "overhang beyond the 45 degree flare");
    check("cover's collar clear of the pinion", cover_ceiling - cap_collar_h - gear_top, cover_ceiling - cap_collar_h - gear_top >= 1.0, "above the pinion's teeth, outside its hub");
    info("cap", [2 * cap_cyl_r, cap_h, cap_top - cap_blend_z, 2 * cap_spigot_r, cap_spigot_len], str("body diameter, height above the cover, height of the round top, spigot diameter and length; sphere radius ", cap_dome_R, ", blended into the body with ", cap_dome_blend, " (the first caps: body 26 x 11.4 with a flat top, spigot 21.8 x 2)"));
    check("front tongue's barb clear of the motor", (motor_y - motor_body / 2) - (lug_c[1] - (slot_r(cover_snaps[2])[0] - cover_barb)), (motor_y - motor_body / 2) - (lug_c[1] - (slot_r(cover_snaps[2])[0] - cover_barb)) >= 1, "under the deck, now that it faces inward");
    check("shaft reaches through the pinion", shaft_top - (gear_top + pinion_hub_h), shaft_top - (gear_top + pinion_hub_h) >= 0, "shaft end above the hub");
    // ---- knob interface ---------------------------------------------------------
    info("mounting", "lowered onto the two knobs, then clamped", "the knob gears locate and transmit rotation; the two clamps hold the attachment on the toy");
    check("socket ends above the toy's front face", knob_floor_gap, knob_floor_gap >= 1.5, "set from the toy's face, not from the knob top: the reach no longer depends on the REFERENCE knob height (when it did, the socket of every gear printed before the toy was measured ended 2.7 mm too high)");
    check("socket reaches down the knob", z_knob_top - z_socket0, z_knob_top - z_socket0 >= 6, str("on the REFERENCE knob, ", knob_h, " mm above the face: measure it"));
    check("grip ribs wholly on the knob", knob_floor_gap + 0.8 + grip_rib_len, knob_h >= knob_floor_gap + 0.8 + grip_rib_len, "a knob at least this tall above the toy's face (REFERENCE knob height); a shorter one is gripped by the lower part of each rib only");
    info("tallest knob the gear takes, above the face", cover_top - skin - z_face, "the socket is open at the top: only the gear cover's roof limits it (was 2 mm above the REFERENCE knob top)");
    check("socket inside the journal sleeve", (gear_sleeve_d - 2 * journal_wall - collet_od) / 2, (gear_sleeve_d - 2 * journal_wall - collet_od) / 2 >= 1, "room for the fingers to open");
    check("sleeve in the printed body's bore, radial", (journal_d + 2 * journal_clr - gear_sleeve_d) / 2, (journal_d + 2 * journal_clr - gear_sleeve_d) / 2 >= 0.2 && (journal_d + 2 * journal_clr - gear_sleeve_d) / 2 <= 0.5, "the bore is frozen at journal_d + 2 journal_clr; the gear's sleeve can follow a measured bore (gear_sleeve_d). This clearance also lets the mesh centre distance vary by as much");
    finger_len = min(collet_slot_len, gear_z0 - z_socket0);   // free length of a finger (the slots stop there)
    check("finger bending strain %", 150 * collet_wall * knob_grip / (finger_len * finger_len), 150 * collet_wall * knob_grip / (finger_len * finger_len) <= 1.5,
          "at the modelled interference; keep below about 1.5 % (PLA and ABS)");
    check("ears clear above the toy's front face", min(z_journal0, cover_tip_z, deck_z - ear_skirt_h) - z_face, min(z_journal0, cover_tip_z, deck_z - ear_skirt_h) - z_face >= 0.5,
          "collar, snap tongues and rims; only the front shoes touch the toy's face (toy thickness measured by the owner)");
    check("body clear of the toy's bottom edge", toy_gap, toy_gap > 0);
    corner = cover_dist([eas_w / 2 - eas_screen_margin_x, eas_screen_y0]);
    check("gear cover clear of the drawing screen", corner, corner >= 0,
          "distance from the cover to the nearest screen corner; PLACEHOLDER screen position, measure where the screen opening starts. A smaller knob gear (lower reduction) clears more");
    info("gear cover beyond the toy's side edge", cover_support(0) - eas_w / 2, "the knob is close to the side edge (REFERENCE)");
    // ---- clamps (docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md) ---------------------
    mat = print_material == "ABS" ? 1 : 0;
    info("clamps", "two compact printed screw clamps, one per side: frame with the thread, a pad on its jaw and a key in the body's rail, screw with knob, pressure foot screwed captive onto the screw", "no metal, no spring; three parts each; they work independently of each other. The frame's key, in the U of the body's side rail, holds the body (REQ-CHAT-20261128-001)");
    info("material", print_material, str("all clamp parts PLA or ABS; clearances for this material: thread ", thread_clr, " mm radial, foot thread ", foot_clr, " mm"));
    info("toy raised above the table", z_back, str("the toy lies on the pads of the two jaws, which stand on the table: its flat back on the pads, its ridge (", eas_ridge_h, " mm, owner's measurement) ", jaw_pad_gap, " mm clear of the jaw. The motors are raised with it"));
    check("jaw thickness", jaw_t, jaw_t >= 6);
    check("jaw reach under the toy", jaw_reach, jaw_reach >= clamp_axis_in + foot_d / 2 && jaw_reach < eas_screen_margin_x, "the jaw reaches under the whole foot");
    info("rear contact area per side, mm2", (pad_x2 - pad_x1) * (frame_wy - 2 * frame_edge), "the flat top of the jaw's pad, edges rounded");
    check("jaw pad under the screw axis", min(clamp_axis_in - pad_x1, pad_x2 - clamp_axis_in), clamp_axis_in - pad_x1 >= 2 && pad_x2 - clamp_axis_in >= 2, str("the toy bears on the pad from ", pad_x1, " to ", pad_x2, " mm in from its edge, the screw is at ", clamp_axis_in, ": the clamping force passes straight through and the frame cannot tilt (on the ridge alone, ", eas_ridge_in + eas_ridge_w / 2, " mm in, it did)"));
    check("jaw pad clear of the toy's ridge", jaw_pad_clr, jaw_pad_clr >= 0.4, "between the ridge's inner face and the foot of the pad's ramp (ridge position measured roughly)");
    check("toy's ridge clear of the jaw", jaw_pad_gap, jaw_pad_gap >= 0.1 && jaw_pad_gap <= 0.5, "the toy bears on the pad, not on the ridge");
    info("foot contact area on the toy's front face, mm2", PI * pow(foot_d - 2.4, 2) / 4, "flat, edge rounded off; directly on the case, nothing between");
    check("foot entirely on the toy's face", clamp_axis_in - foot_d / 2, clamp_axis_in - foot_d / 2 >= 0.5, "distance from the foot to the toy's side edge (REFERENCE: is the frame flat there?)");
    check("foot clear of the drawing screen", eas_screen_margin_x - clamp_axis_in - foot_d / 2, eas_screen_margin_x - clamp_axis_in - foot_d / 2 >= 5, "PLACEHOLDER screen position");
    check("shoe clear of the knob", journal_d / 2 + journal_clr + 3 - knob_d / 2, journal_d / 2 + journal_clr + 3 - knob_d / 2 >= 5, "the shoe under the ear starts this far outside the knob (REFERENCE: is the frame flat there?)");
    info("side guide surfaces per side, mm2", [(guide_lip[2] - guide_lip[1]) * (z_face - max(guide_lip[3], z_back)), (rail_end - guide_lip[2]) * rail_drop], "lip under the ear, and the side rail from the ear to the clamp; both are part of the main body");
    check("frame clear of the gear cover", clamp_y + frame_y0 - cover_support(90), clamp_y + frame_y0 - cover_support(90) >= 0.9, "the frame passes behind the cover");
    check("frame clear of the ear", frame_front_clr, frame_front_clr >= 0.1, str("its front face behind the rear tip of the deck around the gear cover (Y ", ear_tip_y, "; the frame of 464bdf8 overlapped it by ", ear_tip_y - (clamp_y - frame_w / 2), ")"));
    check("frame clear of the drawing screen", clamp_x + frame_x0 - (toy_side - eas_screen_margin_x), clamp_x + frame_x0 - (toy_side - eas_screen_margin_x) >= 2, "the riser's inner end, above the toy's face; PLACEHOLDER screen position");
    check("drawn-back foot passes through the rail's U", z_foot_back - z_face - rail_notch_z - eas_ridge_h, z_foot_back - z_face - rail_notch_z - eas_ridge_h >= 0.8, "with the body risen over a jaw's pad, when the clamp is pulled off");
    d_knob = cover_dist([clamp_x, clamp_y]) - clamp_knob_d / 2;
    check("clamp knob clear of the gear cover", d_knob, d_knob >= 0.5 || clamp_top - clamp_knob_h - stop_reserve >= cover_top + 0.3, "in plan: the knob comes down below the top of the cover");
    check("foot under the riser when drawn back", zf_arm0 - (z_foot_back + foot_h), zf_arm0 - (z_foot_back + foot_h) >= 0.2);
    // the frame keyed into the body's U (REQ-CHAT-20261128-001)
    info("main body", "as printed (727cdae), frozen", "every clamp part is designed to fit it as it is; build.py check compares it with the printed STL");
    info("the rail's U, as printed", [rail_notch, rail_top_c - u_floor_z, rail_t], str("length between the posts, depth from a post top to the floor, rail thickness; floor ", u_floor_z, ", post tops ", rail_top_c, " above the table (model values; the owner reports the U printed square, on supports)"));
    check("key fills the U along the toy's side", key_y_clr, key_y_clr >= 0.1 && key_y_clr <= 0.25, str("gap at each post; the key is ", key_y1 - key_y0, " long in the ", rail_notch, " mm U: the body cannot slide along the toy's side further than this"));
    check("key above the U's floor, shoulders above the posts", key_z_clr, key_z_clr >= 0.2 && key_z_clr <= 0.5, str("the body cannot lift at a clamp further than this (the frame of 464bdf8 allowed ", zf_shoulder - rail_top_c, "). It does not press the body down, which would tip the body up at the front. A toy thicker than ", eas_t, " closes the gap by the difference: with ", eas_t + key_z_clr, " mm the key would no longer slide in"));
    check("spine against the rail", spine_gap, spine_gap <= 0.3, "gap between the spine and the rail's outer face: push the frame in until they touch; the other clamp stops the body the other way");
    check("key's bearing height on the posts", rail_top_c - key_z0, rail_top_c - key_z0 >= 5, "how far the key's ends overlap the posts' faces");
    check("toy down before the key reaches the rail", s_down - key_reach, s_down - key_reach >= 0.3, str("while the frame slides on, the toy rides up over the jaw's pad; it is back down for the last ", s_down, " mm, and the key and shoulders reach over the rail only in the last ", key_reach, " mm (they cover its outer ", key_reach, " mm)"));
    check("key clear of the toy's side", key_x0 - clamp_axis_in - spine_gap - journal_clr, key_x0 - clamp_axis_in - spine_gap - journal_clr >= 1, "with the frame pushed in until the spine touches the rail and the body at the far side of its knob bores");
    check("frame's front edge over the front post", (clamp_y - rail_notch / 2) - (clamp_y + frame_y0), (clamp_y - rail_notch / 2) - (clamp_y + frame_y0) >= 1.5, "length of post under the shoulder in front of the key");
    check("frame's rear edge over the rear post", frame_y1 - rail_notch / 2, frame_y1 - rail_notch / 2 >= 1.5, "length of post under the shoulder behind the key");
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
    wall_y = min(-frame_y0, frame_y1) - frame_edge - thread_d / 2 - (thread_clr + thread_clr_lying);   // to the nearer face of the frame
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
    b = frame_wy - 2 * frame_edge;
    l_jaw = spine_in - jaw_fillet;
    s_jaw = [for (f = [clamp_force, f_hand]) 6 * f * l_jaw / (b * jaw_t * jaw_t)];
    check("jaw bending stress, MPa", s_jaw, s_jaw[1] <= print_yield[mat] / strength_factor, str("at ", clamp_force, " N and at the firm-hand force; along the layers, limit ", print_yield[mat], " (typical value for ", print_material, "), divided by strength_factor"));
    e_sp = spine_in + spine_t / 2;
    s_spine = [for (f = [clamp_force, f_hand]) 6 * f * e_sp / (b * spine_t * spine_t) + f / (b * spine_t)];
    check("spine stress, MPa", s_spine, s_spine[1] <= print_yield[mat] / strength_factor, "bending and tension; along the layers");
        s_top = [for (f = [clamp_force, f_hand]) max(6 * f * key_x0 / (b * riser_h * riser_h), 6 * f * spine_in / (b * pow(zf_top - shoulder_z0, 2)))];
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
    info("clamp size", [frame_x1 - frame_x0, zf_top, frame_wy], "frame: width across the C, height, thickness");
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
    // ---- fits and play of the major parts (REQ-CHAT-20261128-001) ------------------
    fit("knob gear", "socket on the knob, radial", knob_clr, str("grip ribs ", knob_grip, " into the knob; fingers ", collet_slot_len, " mm long, as on the printed gears (owner: fit fine)"));
    fit("knob gear", "socket's lower end above the toy's face", knob_floor_gap, "fixed from the face: the reach no longer depends on the knob's height");
    fit("knob gear", "socket length on the knob", z_knob_top - z_socket0, str("on the REFERENCE knob height ", knob_h, "; the old printed gears reached ", z_knob_top - (gear_z0 - 6.55), " in this body"));
    fit("knob gear", "knob top to the cover's roof", cover_top - skin - z_knob_top, "the socket is open at the top");
    fit("knob gear", "sleeve in the body's bore, radial", (journal_d + 2 * journal_clr - gear_sleeve_d) / 2, "also how far the gear centre distance can vary");
    fit("knob gear", "thrust ring above the deck", 0.15, "the gear rests on its thrust ring");
    fit("knob gear", "top face to the cover's ring", 0.35, "the cover keeps the gear down (new ring; the old 12 mm boss no longer touched the open gear)");
    fit("knob gear", "teeth to the cover's wall", gear_clear);
    fit("gears", "backlash at the pitch circle", 2 * gear_backlash, str("centre distance ", drive_centre, "; it rises by 0.73 mm per mm the centre distance opens"));
    fit("pinion", "bore on the motor shaft, radial", press_clr, str("keyed to the ground flat (", motor_shaft_flat, " deep), M3 screw in an insert"));
    fit("pinion", "teeth above the deck", gear_lift);
    fit("pinion", "hub to the cap opening in the cover, radial", (cap_hole_d - pinion_hub_d) / 2);
    fit("motor", "body in its pocket, each side", bay_clr, str("crush ribs ", bay_rib, " into the motor"));
    fit("motor", "boss in the deck bore, radial", boss_clr, "centres the motor");
    fit("gear cover", "tongue to the slot edge its barb hooks", cover_tongue_clr, "the three tongues locate the cover (was 0.2, with 1.5 mm of room behind)");
    fit("gear cover", "tongue to the slot's ends, each side (knob / front)", [for (s = [cover_snaps[0], cover_snaps[2]]) tongue_r0(s) * tan(slot_half(s)) - tongue_hw(s)], "at the inner corners of the flat tongues");
    fit("gear cover", "barb under the deck", cover_barb, str("along the tongue's axis, at every point across it; holding face ", cover_barb_face, " degrees to the deck (REQ-CHAT-20261128-001: 0.85 at 45; the first covers: 0.4)"));
    fit("gear cover", "tongue to the cover's wall", wall_room, "the tongues are inside the wall");
    fit("gear cover", "lobes inside the deck's edge", seat_room);
    fit("pinion cap", "spigot in the cover's opening, radial", press_clr, "pressed in; the body sits on the roof");
    fit("gear cover", "vertical play when seated", cover_preload, "the holding face passes through the slot's lower edge");
    fit("CYD", "LCD module in the deck opening, each side", lcd_side_clr);
    fit("main body", "shoes on the toy's face", 0, "rest on it; the walls stand on the table at the same time (a thicker toy lifts the walls, a thinner one the shoes)");
    fit("main body", "side guides and rails to the toy's side", side_clr, "REFERENCE toy width");
    fit("main body", "rear wall to the toy's bottom edge", toy_gap);
    fit("main body", "collars, rims, snap tongues above the toy's face", min(z_journal0, cover_tip_z, deck_z - ear_skirt_h) - z_face);
    fit("clamp frame", "key to each post of the rail's U", key_y_clr, "the body cannot slide along the toy's side further");
    fit("clamp frame", "key above the U's floor; shoulders above the posts", key_z_clr, "the body cannot lift at the clamp further (the old frame: 2.8)");
    k_jawF = 3 * print_e[print_material == "ABS" ? 1 : 0] * ((frame_wy - 2 * frame_edge) * pow(jaw_t, 3) / 12) / pow(spine_in, 3);
    fit("clamp frame", "key above the U's floor when tightened: at 150 N / at a firm twist", [key_z_clr + 150 / k_jawF, key_z_clr + 450 / k_jawF], "the jaw bends and the frame rises off the toy by this much more (ESTIMATE from the jaw's stiffness)");
    fit("clamp frame", "spine to the rail's outer face", spine_gap, "push the frame in until they touch");
    fit("clamp frame", "front face to the ear", frame_front_clr, "the old frame overlapped the ear by 0.06");
    fit("clamp frame", "toy's ridge above the jaw", jaw_pad_gap, "the toy bears on the pad");
    fit("clamp frame", "toy's ridge to the pad's ramp", jaw_pad_clr, str("the toy is down again for the last ", s_down, " mm of the frame's travel; the key reaches the rail in the last ", key_reach));
    fit("clamp frame", "pad's flat top under the screw axis, outward / inward", [clamp_axis_in - pad_x1, pad_x2 - clamp_axis_in], "the clamping force passes through the pad");
    fit("clamp screw", "thread in the frame, radial", thread_clr + thread_clr_lying, str("flank overlap ", thread_d / 2 - (thread_minor / 2 + thread_clr + thread_clr_lying)));
    fit("clamp screw", "knob to the gear cover, in plan", cover_dist([clamp_x, clamp_y]) - clamp_knob_d / 2);
    fit("pressure foot", "on the screw's head: thread overlap, radial clearance, free play", [foot_depth - foot_clr, foot_clr, foot_play], "captive");
    fit("pressure foot", "drawn back: above the toy's face, under the riser", [z_foot_back - z_face, zf_arm0 - (z_foot_back + foot_h)]);
    // ---- forces (estimates: typical material values, friction 0.25 in the thread, 0.3 elsewhere) ----
    mu_c = 0.3;  e_m = print_e[print_material == "ABS" ? 1 : 0];
    p_k = tongue_bend(2 * cover_tongue_hw[0], e_m)[0];  p_f = tongue_bend(2 * cover_tongue_hw[1], e_m)[0];   // the two knob tongues, the front one
    a_out = 90 - cover_barb_face;  a_in = atan((cover_barb + cover_tongue_clr + 0.4) / ((cover_barb_z - 0.2) - cover_tip_z));
    cam = function(a) (tan(a) + mu_c) / (1 - mu_c * tan(a));
    pull_t = (2 * p_k + p_f) * cam(a_out);
    push_t = (2 * p_k + p_f) * cam(a_in);
    r_m2 = (thread_d - thread_depth) / 2;  lead2 = atan(thread_pitch / (2 * PI * r_m2));  fr2 = atan(0.25 / cos(thread_flank));
    tpn = r_m2 * tan(lead2 + fr2) + 0.25 * 2.0;                       // N mm per N, as in the clamp checks above
    force("clamp: screw force at 0.5 N m on the knob", 500 / tpn, "an ordinary turn (about 33 N at the knob's rim)");
    force("clamp: screw force at 1.5 N m on the knob", 1500 / tpn, "a firm hand: the load the strength checks use");
    force("clamp: pressure of the foot on the toy at those forces, MPa", [500 / tpn, 1500 / tpn] / (PI * pow(foot_d - 2.4, 2) / 4), "on 191 mm2 of the toy's front face");
    force("clamp: force on the body when it is pushed", "none until it moves the gap", str("the key and shoulders stop the body after ", key_z_clr, " up, ", key_y_clr, " along the side; then the frame and the toy take the push"));
    w_body = 9.8 * (0.156 + 2 * 0.28 + 0.035 + 0.06);   // body plastic + two motors (ESTIMATE 0.28 kg each, not weighed) + board + gears and covers
    y_sh = ear_tip_y - 3;
    force("body: largest press-down at both clamps before its front lifts, N", w_body * (y_sh - motor_y) / (clamp_y - y_sh), str("why the key does not press the body down: ", w_body, " N of body (ESTIMATE) pivots on the shoes' rear edge at Y ", y_sh));
    force("gear cover: force to bend a tongue past the deck, knob / front, N", [p_k, p_f], str("flat tongues ", 2 * cover_tongue_hw[0], " / ", 2 * cover_tongue_hw[1], " wide, ", cover_tongue_t0, " to ", cover_tongue_t1, " thick, ", cover_ceiling - cover_barb_z, " long to the barb, bent ", cover_barb + cover_tongue_clr));
    force("gear cover: to press it on (three tongues), N", push_t, str("lead-in ", a_in, " degrees from vertical"));
    force("gear cover: to pull it off (three tongues), N", pull_t, str("holding faces ", cover_barb_face, " degrees to the deck; they would lock only above friction ", tan(cover_barb_face), ". The covers of REQ-CHAT-20261128-001: about 33 N, with tongues that broke"));
}

report();
