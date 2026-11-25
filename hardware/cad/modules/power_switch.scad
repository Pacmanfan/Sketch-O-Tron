// Sketch-O-Tron CAD — on/off switch opening. No switch is selected: the
// cut-out is built from the placeholder values in config.scad (a snap-in
// rocker; a toggle switch needs a round hole of its bushing diameter instead).
//
// Position: the top of the console, behind the screen. It is reachable from
// above without touching the screen or the knobs, and the raised screen edge
// in front of it shields it from accidental knocks from the user's side.
include <../config.scad>
use <../lib/util.scad>

// Cut-out through the console top (world coordinates).
module switch_cutout() {
    box([switch_x - switch_cut_l / 2, switch_y - switch_cut_w / 2, console_top - skin - 1],
        [switch_x + switch_cut_l / 2, switch_y + switch_cut_w / 2, console_top + 1]);
    // thin the panel to the thickness the switch's snap tabs need
    if (switch_panel_t < skin)
        box([switch_x - switch_cut_l / 2 - 2.5, switch_y - switch_cut_w / 2 - 2.5, console_top - skin - 1],
            [switch_x + switch_cut_l / 2 + 2.5, switch_y + switch_cut_w / 2 + 2.5, console_top - switch_panel_t]);
}

// Coupon: a piece of panel with the cut-out, to try the switch in.
module switch_coupon() {
    translate([-switch_x, -switch_y, -console_top + skin]) difference() {
        box([switch_x - switch_cut_l / 2 - 6, switch_y - switch_cut_w / 2 - 6, console_top - skin],
            [switch_x + switch_cut_l / 2 + 6, switch_y + switch_cut_w / 2 + 6, console_top]);
        switch_cutout();
    }
}

switch_coupon();
