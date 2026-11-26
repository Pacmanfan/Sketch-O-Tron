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
    info("overall width", 2 * tower_x1, "over the two clamp towers (lock levers released: more)");
    info("main body width", width, "over the two ears: the printer bed the main body needs. The clamp towers are separate parts so that this does not grow");
    info("main body depth", clamp_y + tower_half + 1.5 - y_front, "front face to the rear end of the shoe strips");
    info("depth in front of the toy", -y_front);
    info("height: deck (CYD surface)", deck_top, "above the table");
    info("height: gear covers", cover_top);
    info("height: caps over the motor shaft ends", cap_top, "the shaft end is the tallest hardware; only the two small caps reach this height");
    info("for comparison: toy front face / knob top", [z_face, z_knob_top], "REFERENCE");
    // ---- table plane -------------------------------------------------------
    check("motor bottoms level with the toy's back", deck_z - motor_len, deck_z - motor_len == z_back, "both are this far above the table: the clamp hooks need it under the toy. The motors hang from their four screws");
    check("flat bottom", 0, true, "the walls end at Z = 0 and stand on the table; the base plate is inside the walls, flush, with countersunk screws");
    // ---- layout ------------------------------------------------------------
    check("motors below the knobs", knob_y - motor_y, motor_y < knob_y && abs(motor_x - knob_x) < drive_centre / 2, "motor axis toward the user from its knob by this much");
    check("CYD centred between the motors", 0, true, "board centre at X = 0 by construction");
    check("CYD flat", 0, true, "screen parallel to the table, facing up; no console");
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
    knob_d = min([for (h = motor_holes) norm([motor_x + h[0] - knob_x, motor_y + h[1] - knob_y])]);
    check("motor screws clear of the knob gear's bore", knob_d - journal_d / 2 - 1 - (screw_head_d + 0.4) / 2, knob_d - journal_d / 2 - 1 - (screw_head_d + 0.4) / 2 >= 1.5, "nearest screw head to the journal bore");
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
    check("knob engagement", knob_engage, knob_engage <= knob_h - 1.5, "socket ends this far above the toy's front face (REFERENCE knob height)");
    info("socket clear above the front face", z_socket0 - z_face);
    info("knob top to socket ceiling", knob_top_gap, "tolerance for a thicker toy or a taller knob before the knob lifts the attachment");
    check("socket inside the journal sleeve", (journal_d - 2 * journal_wall - collet_od) / 2, (journal_d - 2 * journal_wall - collet_od) / 2 >= 1, "room for the fingers to open");
    finger_len = gear_z0 - z_socket0;
    check("finger bending strain %", 150 * collet_wall * knob_grip / (finger_len * finger_len), 150 * collet_wall * knob_grip / (finger_len * finger_len) <= 1.5,
          "at the modelled interference; keep below about 1.5 % (PLA and ABS)");
    check("ears clear above the toy's front face", min(z_journal0, deck_z - snap_reach, deck_z - ear_skirt_h) - z_face, min(z_journal0, deck_z - snap_reach, deck_z - ear_skirt_h) - z_face >= 0.5,
          "collar, snap tongues and rims; only the front shoes touch the toy's face (REFERENCE toy thickness)");
    check("body clear of the toy's bottom edge", toy_gap, toy_gap > 0);
    corner = norm([eas_w / 2 - eas_screen_margin_x - knob_x, eas_screen_y0 - knob_y]);
    check("gear cover clear of the drawing screen", corner - r_cover_knob, corner >= r_cover_knob,
          "distance from the cover to the nearest screen corner; PLACEHOLDER screen position, measure where the screen opening starts. A smaller knob gear (lower reduction) clears more");
    info("gear cover beyond the toy's side edge", knob_x + r_cover_knob - eas_w / 2, "the knob is close to the side edge (REFERENCE)");
    // ---- clamps (docs/PHYSICAL_DESIGN_SPEC_CLAMP.md) ------------------------------
    info("clamps", "two, one per side: fixed shoe above, side guide, swinging hook below", "locks: printed cam and lever on a steel M4 axle, behind the gear covers");
    info("materials", "PLA or ABS for every printed part", "no TPU, rubber or other soft material anywhere");
    info("toy raised above the table", toy_lift, "the hooks reach under the toy's back: the toy cannot lie on the table. The motors are raised with it");
    check("hook thickness", hook_t, hook_t >= 2.5, "toy_lift less the arm's ground clearance and the cam lift");
    check("arm clear of the table", clamp_ground, clamp_ground >= 0.3, "the arm hangs on its bolt and swings without rubbing");
    check("hook free under the toy when released", cam_lift, cam_lift >= 1.0, "gap between hook and the toy's back with the lever released");
    check("hook reach under the toy", hook_reach, hook_reach >= 8 && hook_reach < eas_screen_margin_x, "rear contact surface");
    info("rear contact area per side, mm2", hook_reach * hook_w, "flat, edges chamfered");
    info("front shoe above the hook, mm2", (shoe_w - hook_edge) * (2 * tower_half + 3), "plus the ring under the ear; flat, edges chamfered");
    check("shoe clear of the drawing screen", eas_screen_margin_x - shoe_w, eas_screen_margin_x - shoe_w >= 5, "PLACEHOLDER screen position");
    check("shoe clear of the knob", journal_d / 2 + journal_clr + 3 - knob_d / 2, journal_d / 2 + journal_clr + 3 - knob_d / 2 >= 5, "the shoe starts this far outside the knob (REFERENCE: is the frame flat there?)");
    check("side guide clearance", side_clr, side_clr >= 0.3 && side_clr <= 1.5, "per side; REFERENCE toy width");
    info("side guide surfaces per side, mm2", [(guide_lip[2] - guide_lip[1]) * (z_face - max(guide_lip[3], z_back)), (2 * tower_half - 3) * (z_face - z_tower0)], "lip under the ear, inner face of the tower");
    lever_arm = pivot_offset - 1.2 + hook_reach / 2;                       // load centre of the hook from the hook's root
    root = pivot_offset - 1.2 - hub_r + hook_reach / 2;
    sigma = 6 * clamp_force * (hook_reach / 2 + pivot_offset - hub_r) / (hook_w * hook_t * hook_t);
    check("hook bending stress, MPa", sigma, sigma <= 20, str("at ", clamp_force, " N per side; PLA yields near 50, ABS near 35 (typical values, not measured for this print)"));
    L = hook_reach / 2 + pivot_offset - hub_r;
    k_pla = 3 * 3000 * (hook_w * pow(hook_t, 3) / 12) / pow(L, 3);
    info("hook stiffness alone, N/mm (PLA / ABS)", [k_pla, k_pla * 2 / 3], "moduli 3000 / 2000 MPa assumed");
    l_f = 7 + side_clr;  heel = pivot_offset - side_clr;                         // tower flange: its screws and the axle, from the edge it rocks on
    k_flange = 3 * 3000 * (2 * tower_half * pow(tower_cap_t, 3) / 12) / (1.5 * heel * heel * l_f);
    l_b = z_tower0 - z_bolt0;  arm = pivot_offset + hook_reach / 2;
    k_bolt = 200000 * (PI * pow(pivot_d * 0.8, 4) / 64) / (arm * arm * l_b);
    k_all = 1 / (1 / k_pla + 1 / k_flange + 1 / k_bolt);
    info("clamp stiffness, N/mm (PLA, estimate)", k_all, "hook, tower flange and axle bending in series; the toy's housing and the axle's play make it softer still. NOT measured");
    info("force change per 1/12 turn of the nut, N (estimate)", k_all * pivot_pitch / 12, "half a flat of the nut. A rigid clamp is sensitive: adjust in small steps and judge by the lever, which must close with a light push");
    m_bolt = clamp_force * (pivot_offset + hook_reach / 2);
    s_bolt = m_bolt / (PI * pow(pivot_d * 0.8, 3) / 32);
    check("axle bending stress, MPa", s_bolt, s_bolt <= 400, "steel bolt, core diameter 0.8 d; class 8.8 yields at 640");
    slope = atan((cam_lift + cam_over) / (cam_ramp * PI / 180 * (cam_r[0] + cam_r[1]) / 2));
    info("cam ramp angle, degrees", slope, "at the middle of the track");
    hand = clamp_force * tan(slope + 17) * ((cam_r[0] + cam_r[1]) / 2) / (lever_len - 7);
    check("force on the lever to lock, N", hand, hand <= 10, str("at ", clamp_force, " N clamping force, friction 0.3 assumed: a light push"));
    info("lever travel, degrees", lever_turn, "released: pointing outward; locked: pointing to the rear, along the toy's side");
    check("over-centre crest", cam_over, cam_over >= 0.1 && cam_over <= 0.3, "the cam rises this far above its seat first; the lever has to be pushed back over it to release");
    check("locked arm held by its key", cam_lift + key_h - key_groove - (cam_lift + 0.5), key_h - key_groove - 0.5 >= 0.8, "depth of the key in the pocket under the tower when lifted: form fit against swinging");
    check("released arm swings under the tower", z_tower0 + key_groove - (z_hub1 + key_h), z_tower0 + key_groove - (z_hub1 + key_h) >= 0.2 && key_h - (z_tower0 - z_hub1) >= 0.6, "the key runs in the groove; its ends are the open and closed stops");
    check("axle guided in the tower", tower_block_h + cam_base_t, tower_block_h + cam_base_t >= 3 * pivot_d, "length of the hole around the bolt");
    check("nut on the bolt", z_bolt1 - z_nut1, z_bolt1 - z_nut1 >= 0.5 && z_bolt1 - z_nut1 <= 4, "thread above the nut = how far the hook can be let down; tightening is not limited");
    check("bolt end under the tower roof", z_slot1 - (z_bolt1 + cam_lift), z_slot1 - (z_bolt1 + cam_lift) >= 0.5 && deck_top - z_slot1 >= 2);
    check("tower screws clear of the gear cover", norm([tower_screws[0][0] - knob_x, tower_screws[0][1] - knob_y]) - r_cover_knob - screw_head_d / 2, norm([tower_screws[0][0] - knob_x, tower_screws[0][1] - knob_y]) - r_cover_knob - screw_head_d / 2 >= 1);
    check("deck thick enough for the tower's inserts", deck_top - z_face - clamp_insert_len - 0.6, deck_top - z_face - clamp_insert_len - 0.6 >= 1.5, "material under the insert holes in the shoe strip (PLACEHOLDER insert size)");
    info("locks", "behind the gear covers, at the sides, below the deck top", "nothing of the clamps is on the deck in front of the gear covers, on the front wall or near the CYD, switch or jack");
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
    check("switch and jack on the front wall", abs(jack_x - switch_x), true, "both face the user; centre to centre distance");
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
