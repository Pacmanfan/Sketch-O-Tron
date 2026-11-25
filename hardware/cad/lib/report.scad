// Sketch-O-Tron CAD — clearance and consistency report.
//
// report() prints one line per check (echo); build.py turns the lines into
// documentation/clearance_report.md and fails when a check fails.
// A check compares geometry that follows from config.scad. It cannot be
// better than its inputs: checks that rest on a placeholder or on unverified
// reference values say so in their note.
include <../config.scad>

function _st(ok) = ok ? "PASS" : "FAIL";
module check(name, value, ok, note = "") { echo("CHECK", name, value, _st(ok), note); }
module info(name, value, note = "") { echo("CHECK", name, value, "INFO", note); }

// Outer surface of a belt strand: distance from the line of centres at height y.
function strand(y) = pd_motor / 2 + (pd_knob - pd_motor) / 2 * (y - motor_y) / drive_centre + belt_t;

module report() {
    // ---- layout ------------------------------------------------------------
    info("overall width", 2 * x_out, "needs a printer bed at least this wide (or diagonal) for the main bridge");
    info("overall depth", y_drive_end - y_front, "of which in front of the toy's bottom edge: see next line");
    info("depth in front of the toy", -y_front);
    info("overall height above the desk", console_top - z_desk);
    info("toy bottom edge lifted by", clip_nose_t, "the clip noses sit under the toy");
    check("motors below the knobs", knob_y - knob_d / 2 - (motor_y + motor_body / 2), motor_y + motor_body / 2 < knob_y - knob_d / 2,
          "gap between knob and motor body along Y; the motor axis is toward the user");
    check("motor body clear of the toy edge wall", y_wall_back - (motor_y + motor_body / 2 + motor_adjust), y_wall_back - (motor_y + motor_body / 2 + motor_adjust) >= 5,
          "with the motor at the rear end of its slots; this space is the rear cable trunk");
    check("CYD centred", 0, true, "the console and the board are symmetric about X = 0 by construction");
    check("display tilt from vertical", display_tilt, display_tilt >= 25 && display_tilt <= 35, "specified range 25..35 degrees");
    // ---- transmission ------------------------------------------------------
    info("transmission", transmission);
    info("centre distance motor - knob", drive_centre, transmission == "belt" ? str("from a ", belt_len, " mm belt, ", z_motor, " and ", z_knob, " teeth") : "pinion + idler + knob gear in line");
    info("reduction", drive_ratio, "motor revolutions per knob revolution");
    check("spindle stack", plate_z - journal_below - (z_cup_top + float_up), plate_z - journal_below - (z_cup_top + float_up) >= 0,
          "journal end above the cup hub with the cup lifted by float_up");
    check("cup drop when off the toy", float_down, float_down >= 0.5 && float_down <= cup_hex_len - 2.3,
          "set by retain_screw_len; the hex must stay engaged by at least 2 mm");
    check("retaining screw thread in the cup", cup_roof - 0.3, cup_roof - 0.3 >= 2.5, "holds only the cup's own weight");
    check("knob engagement", knob_engage, knob_engage <= knob_h - 1, "cup stays clear of the toy's front face (REFERENCE knob height)");
    check("cup inside the shroud", drive_half - skin - cup_od / 2, drive_half - skin - cup_od / 2 >= 1.5);
    check("cup clear of the stop posts", norm(stop_posts[0]) - stop_post_d / 2 - (use_pads ? 1.2 : 0) - cup_od / 2,
          norm(stop_posts[0]) - stop_post_d / 2 - (use_pads ? 1.2 : 0) - cup_od / 2 >= 1.0, "includes the TPU cap");
    check("stop posts on the toy", min(eas_w / 2 - (knob_x + stop_posts[0][0]) , knob_y + stop_posts[0][1] - stop_post_d / 2 - 1.2),
          knob_y + stop_posts[0][1] - stop_post_d / 2 - 1.2 >= 0, "the post nearest the bottom edge still stands on the front face");
    check("bearing seat wall", drive_half - bearing[1] / 2, drive_half - bearing[1] / 2 >= 4);
    if (transmission == "belt") {
        check("knob pulley inside the cover", drive_half - skin - (pd_knob - 0.76 + 2.4) / 2, drive_half - skin - (pd_knob - 0.76 + 2.4) / 2 >= 1);
        check("belt clear of the plate screw heads", plate_rear[0] - screw_head_d / 2 - strand(plate_rear[1]), plate_rear[0] - screw_head_d / 2 - strand(plate_rear[1]) >= 0.5);
        check("belt clear of the motor screw heads", motor_hole_pitch / 2 - screw_head_d / 2 - strand(motor_y + motor_hole_pitch / 2 + motor_adjust),
              motor_hole_pitch / 2 - screw_head_d / 2 - strand(motor_y + motor_hole_pitch / 2 + motor_adjust) >= 0.5, "PLACEHOLDER hole pattern");
        check("belt cover screw posts clear of the knob pulley", norm([belt_cover_screws[1][0], belt_cover_screws[1][1] - knob_y]) - 4.25 - (pd_knob - 0.76 + 2.4) / 2,
              norm([belt_cover_screws[1][0], belt_cover_screws[1][1] - knob_y]) - 4.25 - (pd_knob - 0.76 + 2.4) / 2 >= 1);
    } else {
        check("knob gear inside the cover", drive_half - skin - gear_module * (gear_z_knob + 2) / 2, drive_half - skin - gear_module * (gear_z_knob + 2) / 2 >= 0.8);
    }
    check("motor shaft under the cover", plate_top + cover_h - (plate_z + motor_boss_h + motor_shaft_len), plate_top + cover_h - (plate_z + motor_boss_h + motor_shaft_len) >= 1);
    check("retaining screw head under the cover", plate_top + cover_h - (pulley_top + 0.5 + float_down + float_up + screw_head_h),
          plate_top + cover_h - (pulley_top + 0.5 + float_down + float_up + screw_head_h) >= 1, "with the cup lifted by float_up");
    check("motor screw reach", plate_t + motor_thread_depth - 1, true, str("use M3 x ", plate_t + motor_thread_depth - 1, " or shorter (PLACEHOLDER thread depth)"));
    // ---- retention ---------------------------------------------------------
    info("clips", len(clip_x) + 2, "four on the bottom-edge wall, one in each cheek");
    check("clip bending strain %", 150 * clip_t * (clip_nose + clip_preload) / (clip_len * clip_len), 150 * clip_t * (clip_nose + clip_preload) / (clip_len * clip_len) <= 1.5,
          "at full deflection; keep below about 1.5 % for PETG");
    check("cheek thickness", x_out - x_cheek, x_out - x_cheek >= 4);
    check("nose lead-in fits under the toy", clip_nose_t - 0.5 - clip_nose / tan(30), clip_nose_t - 0.5 - clip_nose / tan(30) >= 0.3);
    check("drive housing clear of the drawing screen", eas_screen_y0 - y_drive_end, eas_screen_y0 - y_drive_end >= 0,
          "PLACEHOLDER screen position: measure the distance from the bottom edge to the screen opening");
    // ---- console and CYD ---------------------------------------------------
    check("console above the belt covers", console_top - cover_top, console_top - cover_top >= 0);
    check("LCD behind the bezel", lcd_gap, lcd_gap > 0, "no pressure on the panel");
    check("screen recess", bezel_t + lcd_gap, bezel_t + lcd_gap <= 3, "LCD surface below the outer bezel surface");
    check("stand-off screw length", -pcb_n - 0.8 + cyd_pcb_t, true, str("M3 x 6 self-tapping: ", -pcb_n - 0.8, " mm of plastic under the PCB"));
    usb_room = x_bay_in - (cyd_pcb_l / 2 + 0.6);
    check("micro-USB: room beside the board edge", usb_room, usb_room >= usb_plug_len + 2,
          str("a right-angle plug (", usb_plug_len, " mm, PLACEHOLDER) fits; a straight plug needs about 45 mm and does NOT fit"));
    usb_z = face_z(face_c + flip * cyd_usb_offset, pcb_n - cyd_pcb_t - cyd_usb_h / 2);
    check("micro-USB above the shoulder cover", usb_z - usb_open[1] / 2 - (z_rim + skin), usb_z - usb_open[1] / 2 - (z_rim + skin) >= 3, "REFERENCE connector position");
    check("microSD edge is the upper edge", sd_up ? 1 : 0, sd_up, "card is reached through the well in the console top");
    check("microSD well clear of the switch", switch_x - switch_cut_l / 2 - 2.5 - (sd_x_mid + sd_well[0] / 2), switch_x - switch_cut_l / 2 - 2.5 - (sd_x_mid + sd_well[0] / 2) >= 2);
    sd_n = pcb_n - cyd_pcb_t - cyd_sd_h / 2;
    sd_u = (console_top - skin - z_rim - sd_n * sin(display_tilt)) / cos(display_tilt);
    info("microSD: card edge below the console top", sd_u - (face_c + cyd_pcb_w / 2), "along the slope, from the PCB edge to the top surface; the well is open down to the board");
    check("microSD well inside the console top", y_shell_rear - skin - (face_y(sd_u, sd_n) - 3 + sd_well[1]), y_shell_rear - skin - (face_y(sd_u, sd_n) - 3 + sd_well[1]) >= 1);
    // switch body against the components on the back of the board
    zb = console_top - skin - switch_body_depth;
    nb = pcb_n - cyd_pcb_t - cyd_back_h;
    ub = min((zb - z_rim - nb * sin(display_tilt)) / cos(display_tilt), face_c + cyd_pcb_w / 2);
    check("switch body clear of the board", switch_y - switch_cut_w / 2 - face_y(ub, nb), switch_y - switch_cut_w / 2 - face_y(ub, nb) >= 1.5, "PLACEHOLDER switch and component heights");
    check("switch inside the console", console_half_w - skin - 8 - (switch_x + switch_cut_l / 2 + 2.5), console_half_w - skin - 8 - (switch_x + switch_cut_l / 2 + 2.5) >= 0, "clear of the rear cover lug");
    // ---- power -------------------------------------------------------------
    check("jack nut under the motor", motor_z0 - (jack_z + jack_r), motor_z0 - (jack_z + jack_r) >= 0.2, "PLACEHOLDER jack");
    check("jack body in the rear trunk", y_wall_back - (jack_y + jack_r), y_wall_back - (jack_y + jack_r) >= 0.4);
    // ---- electronics -------------------------------------------------------
    info("electronics tray", tray_size, "grid of pilot holes, removable");
    board_low = face_z(face_c - cyd_pcb_w / 2, pcb_n - cyd_pcb_t - cyd_back_h);
    info("height above the tray under the CYD", board_low - (floor_top + tray_lift + tray_t), "lowest point of the board's rear components (PLACEHOLDER height) above the tray");
    info("height above the tray at the rear", z_rim + 20 - (floor_top + tray_lift + tray_t), "behind the board, inside the console");
    info("motor bay floor to motor", motor_z0 - floor_top, "space under each motor (wiring, air)");
    // ---- heights -----------------------------------------------------------
    info("Z desk / toy back / toy front / knob top", [z_desk, 0, z_face, z_knob_top]);
    info("Z drive plate underside (motor face) / top", [plate_z, plate_top]);
    info("Z belt mid-plane / belt cover top / console top", [belt_z, cover_top, console_top]);
}

report();
