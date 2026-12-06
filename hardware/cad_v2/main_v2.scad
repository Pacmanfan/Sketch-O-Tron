// Sketch-O-Tron V2 mechanical redesign — entry point. CONCEPT SKELETON (SOT-MECH-011).
//
// Views of the reference geometry and the layout study. There are NO printable parts in V2 yet:
// build_v2.py check fails if an STL appears under hardware/cad_v2/. Set `view`:
//   "reference"      the toy, its knobs, the drawing window (PLACEHOLDER, magenta), the clamping band the
//                    brief allows (green) and the largest knob gear the placeholder window leaves (magenta rings)
//   "motor_options"  left knob: a NEMA 14 frame at its smallest centre distance with the 30 : 49 pair that
//                    distance allows; right knob: the owned motor and the V1 39 : 49 pair, as built
//   "cyd_sides"      the CYD where V1 puts it, USB end (red) and microSD edge (blue), with the sides the
//                    brief assigns to the connectors
include <config_v2.scad>
use <lib/reference_v2.scad>
use <../cad/lib/util.scad>

// motor bottoms in the plane of the toy's lowest point, as in V1 (SOT-MECH-002, within 0.2 mm)
motor_floor = 0;                                                    // [C]
deck_v1     = deck_top_for(m17_len, motor_floor);                   // [C] V1's deck top in these coordinates
gear_z_v1   = deck_v1 + gear_lift;                                  // [C]
cd_v1       = gear_module * (z_pinion_v1 + z_knob_v1) / 2;          // [C] 44
cd_14       = cd_min_front(m14_body);                               // [C]
z_sum_14    = ceil(2 * cd_14 / gear_module);                        // [C]
z_pin_14    = z_sum_14 - z_knob_v1;                                 // [C]
cd_14_used  = gear_module * z_sum_14 / 2;                           // [C]

module reference_view() {
    toy_ref(); window_ref(); knobs_ref(); clamp_band_ref();
    for (s = [-1, 1]) knob_limit_ref(s);
    zt = z_knob_top + 2;
    label("drawing window: PLACEHOLDER position", [0, window_y0 + window_h / 2], zt, 6, col = "white");
    label("clamping band: front edge to the window (rear edge is a PLACEHOLDER)", [0, clamp_band / 2 + 6], zt, 4);
    label("magenta rings: largest knob gear with a cover / bare (PLACEHOLDER window)", [0, -16], zt, 4.2, col = "#7a007a");
}

module motor_options_view() {
    toy_ref(); window_ref(); knobs_ref();
    // right: as built (owned motor, 39 : 49, centre distance 44)
    translate([knob_x, knob_y - cd_v1, 0]) motor_ref(m17_body, m17_len, m17_boss_d, m17_boss_h, m17_shaft_d, m17_shaft_len, m17_hole_pitch, c_m17, motor_floor);
    translate([knob_x, knob_y - cd_v1, 0]) gear_ref(gear_module, z_pinion_v1, "#ffd166", gear_z_v1);
    translate([knob_x, knob_y, 0]) gear_ref(gear_module, z_knob_v1, "#f2a33a", gear_z_v1);
    // left: a NEMA 14 frame (shortest candidate) at its smallest centre distance in front of the toy
    translate([-knob_x, knob_y - cd_14_used, 0]) motor_ref(m14_body, m14_len_short, m14_boss_d, m14_boss_h, m14_shaft_d, 21, m14_hole_pitch, c_m14, motor_floor);
    translate([-knob_x, knob_y - cd_14_used, 0]) gear_ref(gear_module, z_pin_14, "#ffd166", gear_z_v1);
    translate([-knob_x, knob_y, 0]) gear_ref(gear_module, z_knob_v1, "#f2a33a", gear_z_v1);
    for (s = [-1, 1]) knob_limit_ref(s);
    zt = z_knob_top + 6;
    label(str("V1 as built: owned motor, ", z_pinion_v1, " : ", z_knob_v1, ", ratio ", round(z_knob_v1 / z_pinion_v1 * 100) / 100, ", centre ", cd_v1), [knob_x - 20, knob_y - cd_v1 - 34], zt, 4.2);
    label(str("NEMA 14 frame: ", z_pin_14, " : ", z_knob_v1, ", ratio ", round(z_knob_v1 / z_pin_14 * 100) / 100, ", centre ", cd_14_used), [-knob_x + 20, knob_y - cd_14_used - 30], zt, 4.2);
    label("study only: rests on the REFERENCE knob position and the PLACEHOLDER window", [0, -78], zt, 4.2, col = "#7a007a");
}

module cyd_sides_view() {
    toy_ref(); window_ref(); knobs_ref();
    for (s = [-1, 1]) translate([s * knob_x, knob_y - cd_v1, 0]) motor_ref(m17_body, m17_len, m17_boss_d, m17_boss_h, m17_shaft_d, m17_shaft_len, m17_hole_pitch, c_m17, motor_floor);
    cyd_ref(deck_v1 - cyd_lcd_h);
    zt = deck_v1 + 4;
    label("USB (as built: RIGHT end)", [cyd_pcb_l / 2 + 2, cyd_study_y + 8], zt + 6, 4, "left", c_usb);
    label("microSD edge (toward the user)", [0, cyd_study_y - cyd_pcb_w / 2 - 6], zt, 4, col = c_sd);
    label("V2 brief: LEFT side = power button + USB", [-knob_x - 10, -82], zt, 4.5);
    label("V2 brief: RIGHT side = barrel jack", [knob_x + 10, -82], zt, 4.5);
    label("V1: switch and jack in the FRONT face", [0, -96], zt, 4.5, col = "#7a007a");
}

if (view == "reference") reference_view();
else if (view == "motor_options") motor_options_view();
else if (view == "cyd_sides") cyd_sides_view();
else assert(false, str("unknown view: ", view));
