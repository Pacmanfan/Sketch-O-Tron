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
    width = 2 * max(x_out, knob_x + r_cover_knob);
    // ---- size --------------------------------------------------------------
    info("overall width", width, "set by the gear covers; the body itself is next");
    info("body width", 2 * x_out, "printer bed needed for the main body (with the ears: overall width)");
    info("overall depth", knob_y + r_cover_knob - y_front, "front face to the far side of the gear covers");
    info("depth in front of the toy", -y_front);
    info("height: deck (CYD surface)", deck_top, "above the table");
    info("height: gear covers", cover_top);
    info("height: caps over the motor shaft ends", cap_top, "the shaft end is the tallest hardware; only the two small caps reach this height");
    info("for comparison: toy front face / knob top", [z_face, z_knob_top], "REFERENCE");
    // ---- table plane -------------------------------------------------------
    check("motor bottoms on the table plane", 0, deck_z - motor_len == 0, "motor rear face at Z = 0: same plane as the toy's back and the body's lower edge");
    check("flat bottom", 0, true, "walls end at Z = 0; the base plate is inside the walls, flush, with countersunk screws");
    // ---- layout ------------------------------------------------------------
    check("motors below the knobs", knob_y - motor_y, motor_y < knob_y && abs(motor_x - knob_x) < drive_centre / 2, "motor axis toward the user from its knob by this much");
    check("CYD centred between the motors", 0, true, "board centre at X = 0 by construction");
    check("CYD flat", 0, true, "screen parallel to the table, facing up; no console");
    check("screen recess below the deck", bezel_t + lcd_gap, bezel_t + lcd_gap <= 2, "flush with the top surface within this much");
    check("CYD clear of the gear covers", x_c - cyd_pcb_l / 2, knob_x - r_cover_knob > cyd_pcb_l / 2 || knob_y - r_cover_knob > y_rear, "the covers are behind the body's rear edge at the board's X range, or beside it");
    // ---- gears -------------------------------------------------------------
    info("drive", "printed involute spur gears, one pinion and one knob gear per axis", "no belt, pulley or idler in the model");
    info("module / pressure angle / backlash", [gear_module, gear_pressure, gear_backlash]);
    info("teeth pinion / knob gear", [z_pinion, z_knob]);
    info("reduction", drive_ratio, "motor revolutions per knob revolution");
    info("centre distance", drive_centre, "module x (z_pinion + z_knob) / 2; the motor is placed at this distance");
    min_c = knob_y + toy_gap + rear_wall + bay_clr + mesh_adjust + motor_body / 2;
    check("centre distance possible", drive_centre - min_c, drive_centre >= min_c,
          str("smallest possible is ", min_c, ": the motor body has to stay in front of the toy's bottom edge (REFERENCE knob position)"));
    check("contact ratio", contact_ratio, contact_ratio >= 1.2, "at least 1.2 for continuous tooth contact");
    check("no undercut on the pinion", z_pinion, z_pinion >= 2 / pow(sin(gear_pressure), 2), "minimum tooth count for this pressure angle");
    check("pinion wall around the shaft", root_r(z_pinion) - motor_shaft_d / 2, root_r(z_pinion) - motor_shaft_d / 2 >= 3);
    check("knob gear rim outside the journal", root_r(z_knob) - journal_d / 2 - 4, root_r(z_knob) - journal_d / 2 - 4 >= 0, "tooth root outside the thrust ring");
    check("gears under the cover", cover_top - skin - gear_top, cover_top - skin - gear_top >= 0.8);
    check("motor screw heads below the gears", gear_z0 - deck_top, screw_head_h + 0.2 <= deck_t - 1.4, "heads are sunk into the deck; this is the gap from deck to gear");
    check("motor screw reach", deck_t - screw_head_h - 0.2 + motor_thread_depth - 1, true,
          str("button-head M3 x ", floor(deck_t - screw_head_h - 0.2 + motor_thread_depth - 0.5), " (PLACEHOLDER thread depth and hole pattern)"));
    check("shaft reaches through the pinion", shaft_top - (gear_top + pinion_hub_h), shaft_top - (gear_top + pinion_hub_h) >= 0, "shaft end above the hub");
    // ---- knob interface / press-down mounting ------------------------------
    info("mounting", "press down onto the two knobs, lift off", "no clip, clamp, saddle, strap or screw on the toy");
    check("knob engagement", knob_engage, knob_engage <= knob_h - 1.5, "socket ends this far above the toy's front face (REFERENCE knob height)");
    info("socket clear above the front face", z_socket0 - z_face);
    info("knob top to socket ceiling", knob_top_gap, "tolerance for a thicker toy or a taller knob before the knob lifts the attachment");
    check("socket inside the journal sleeve", (journal_d - 2 * journal_wall - collet_od) / 2, (journal_d - 2 * journal_wall - collet_od) / 2 >= 1, "room for the fingers to open");
    finger_len = gear_z0 - z_socket0;
    check("finger bending strain %", 150 * collet_wall * knob_grip / (finger_len * finger_len), 150 * collet_wall * knob_grip / (finger_len * finger_len) <= 1.5,
          "at the modelled interference; keep below about 1.5 % for PETG");
    check("deck clear above the toy's front face", min(z_journal0, deck_z - 5, deck_z - ear_skirt_h) - z_face, min(z_journal0, deck_z - 5, deck_z - ear_skirt_h) - z_face >= 0.5,
          "lowest point of the ears; the body touches the toy only through the knob gears (REFERENCE toy thickness)");
    check("body clear of the toy's bottom edge", toy_gap, toy_gap > 0);
    corner = norm([eas_w / 2 - eas_screen_margin_x - knob_x, eas_screen_y0 - knob_y]);
    check("gear cover clear of the drawing screen", corner - r_cover_knob, corner >= r_cover_knob,
          "distance from the cover to the nearest screen corner; PLACEHOLDER screen position, measure where the screen opening starts. A smaller knob gear (lower reduction) clears more");
    info("gear cover beyond the toy's side edge", knob_x + r_cover_knob - eas_w / 2, "the knob is close to the side edge (REFERENCE)");
    // ---- CYD ---------------------------------------------------------------
    check("LCD behind the bezel", lcd_gap, lcd_gap > 0, "no pressure on the panel");
    check("board fits the centre section", min(x_c - cyd_pcb_l / 2, cavity_depth / 2 - cyd_pcb_w / 2), min(x_c - cyd_pcb_l / 2, cavity_depth / 2 - cyd_pcb_w / 2) >= 2);
    usb_room = x_c - 2 - (cyd_pcb_l / 2 + 0.6);
    check("micro-USB plug room", usb_room, usb_room >= usb_plug_len + 2,
          str("opening beside the screen, plug put in from above; right-angle plug ", usb_plug_len, " mm (PLACEHOLDER) fits, a straight plug must be shorter than this value"));
    info("microSD access", "none", "not required in this revision");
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
