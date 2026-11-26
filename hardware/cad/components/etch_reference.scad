// Reference only — the Etch A Sketch. NEVER part of a printable export.
// Simplified body from the reference values in config.scad; the screen
// opening is a placeholder (its real position is not known). The toy is
// drawn toy_lift above the table, where the clamps hold it.
include <../config.scad>
use <../lib/util.scad>

module etch_reference(alpha = 0.35) {
    translate([0, 0, toy_lift]) color("#d42a20", alpha) difference() {
        rbox([-eas_w / 2, 0, 0], [eas_w / 2, eas_h, eas_t], eas_corner_r);
        // drawing screen (placeholder position and size)
        box([-eas_w / 2 + eas_screen_margin_x, eas_screen_y0, eas_t - 1.5],
            [eas_w / 2 - eas_screen_margin_x, eas_screen_y0 + eas_screen_h, eas_t + 1]);
    }
    translate([0, 0, toy_lift]) color("#b9b9b9", 0.6)
        box([-eas_w / 2 + eas_screen_margin_x, eas_screen_y0, eas_t - 1.6],
            [eas_w / 2 - eas_screen_margin_x, eas_screen_y0 + eas_screen_h, eas_t - 1.5]);
    for (s = [-1, 1]) color("#f4f4f4") zcyl(knob_d, z_face, z_knob_top, [s * knob_x, knob_y]);
}

etch_reference(1);
