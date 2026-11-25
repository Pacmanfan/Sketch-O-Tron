// Sketch-O-Tron CAD — CYD mounting (part of the main body, revision 2).
//
// The board lies FLAT, screen up, centred between the motors, in the top
// deck of the body: no console, no tilt.
//   * The deck is the bezel: an opening for the active area, and under it a
//     pocket for the LCD module, so that the screen is bezel_t + lcd_gap
//     below the top surface and nothing presses on the panel.
//   * The board is screwed from below, by its four PCB holes (manufacturer
//     drawing), to bosses under the deck.
//   * micro-USB: the connector is on a short edge and points sideways at a
//     motor. An opening in the deck beside the screen lets a plug be put in
//     from above; it adds no height. A right-angle plug fits; a straight one
//     needs a short body (report: "micro-USB plug room").
//   * microSD: no access (not required in this revision).
// Everything hangs from the deck, so it prints without support with the
// body upside down.
include <../config.scad>
use <../lib/util.scad>

// Bosses under the deck for the board's four screws.
module cyd_mount_add() {
    for (x = [-1, 1], y = [-1, 1]) zcyl(7, z_pcb, deck_z + 0.01, [x * cyd_hole_dx / 2, cyd_y + y * cyd_hole_dy / 2]);
}

module cyd_mount_cut() {
    ax = flip * cyd_active_dx;
    // opening for the active area, widening upward
    hull() {
        box([ax - cyd_active_l / 2 - view_margin, cyd_y - cyd_active_w / 2 - view_margin, deck_top - bezel_t - 0.1],
            [ax + cyd_active_l / 2 + view_margin, cyd_y + cyd_active_w / 2 + view_margin, deck_top - bezel_t]);
        box([ax - cyd_active_l / 2 - view_margin - 1, cyd_y - cyd_active_w / 2 - view_margin - 1, deck_top],
            [ax + cyd_active_l / 2 + view_margin + 1, cyd_y + cyd_active_w / 2 + view_margin + 1, deck_top + 0.1]);
    }
    // pocket for the LCD module under the bezel
    box([-cyd_lcd_l / 2 - 0.5, cyd_y - cyd_lcd_w / 2 - 0.5, deck_z - 0.1], [cyd_lcd_l / 2 + 0.5, cyd_y + cyd_lcd_w / 2 + 0.5, deck_top - bezel_t]);
    // screw pilots (stop short of the top surface)
    for (x = [-1, 1], y = [-1, 1]) zcyl(screw_pilot_d, z_pcb - 1, deck_top - 0.8, [x * cyd_hole_dx / 2, cyd_y + y * cyd_hole_dy / 2]);
    // micro-USB plug opening beside the screen
    box([usb_side * (cyd_pcb_l / 2 - 1.5), usb_y - usb_open_w / 2, deck_z - 1], [usb_side * (x_c - 2), usb_y + usb_open_w / 2, deck_top + 1]);
}

// Stand-alone sample of the mounting area (also the coupon for the bezel fit).
module cyd_mount_sample() {
    difference() {
        union() {
            box([-cyd_pcb_l / 2 - 6, cyd_y - cyd_pcb_w / 2 - 4, deck_z], [cyd_pcb_l / 2 + 6, cyd_y + cyd_pcb_w / 2 + 4, deck_top]);
            cyd_mount_add();
        }
        cyd_mount_cut();
    }
}

cyd_mount_sample();
