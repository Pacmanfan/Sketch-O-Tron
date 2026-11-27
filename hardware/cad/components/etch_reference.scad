// Reference only — the Etch A Sketch. NEVER part of a printable export.
// Simplified body from the reference values in config.scad; the screen
// opening is a placeholder (its real position is not known). The back is not
// flat: a ridge eas_ridge_h high runs round it, eas_ridge_in from the edge (owner's
// measurement; assumed all the way round). The toy is drawn with that ridge
// z_back above the table, on the pads of the clamp jaws.
include <../config.scad>
use <../lib/util.scad>

module etch_reference(alpha = 0.35) {
    translate([0, 0, z_back]) color("#d42a20", alpha) difference() {
        union() {
            rbox([-eas_w / 2, 0, eas_ridge_h], [eas_w / 2, eas_h, eas_t], eas_corner_r);
            difference() {                                              // the ridge under the back
                rbox([-eas_w / 2 + eas_ridge_in, eas_ridge_in, 0], [eas_w / 2 - eas_ridge_in, eas_h - eas_ridge_in, eas_ridge_h + 0.01], 1);
                rbox([-eas_w / 2 + eas_ridge_in + eas_ridge_w, eas_ridge_in + eas_ridge_w, -1], [eas_w / 2 - eas_ridge_in - eas_ridge_w, eas_h - eas_ridge_in - eas_ridge_w, eas_ridge_h + 1], 1);
            }
        }
        // drawing screen (placeholder position and size)
        box([-eas_w / 2 + eas_screen_margin_x, eas_screen_y0, eas_t - 1.5],
            [eas_w / 2 - eas_screen_margin_x, eas_screen_y0 + eas_screen_h, eas_t + 1]);
    }
    translate([0, 0, z_back]) color("#b9b9b9", 0.6)
        box([-eas_w / 2 + eas_screen_margin_x, eas_screen_y0, eas_t - 1.6],
            [eas_w / 2 - eas_screen_margin_x, eas_screen_y0 + eas_screen_h, eas_t - 1.5]);
    for (s = [-1, 1]) color("#f4f4f4") zcyl(knob_d, z_face, z_knob_top, [s * knob_x, knob_y]);
}

etch_reference(1);
