// Sketch-O-Tron CAD — CYD mounting (part of the main body).
//
// The board lies FLAT, screen up, centred between the motors, in the top
// deck of the body: no console, no tilt.
//   * FLUSH SCREEN: the deck has an opening the size of the whole LCD module
//     and the module sits in it, its surface level with the deck top
//     (screen_recess = 0). Nothing overlaps the screen, so nothing presses on
//     the panel or the touch surface. How flush it really is depends on the
//     height of the LCD above the PCB (cyd_lcd_h), which is a reference
//     value: measure it, or adjust screen_recess after the bezel coupon.
//   * The board is screwed from below, by its four PCB holes (manufacturer
//     drawing), into M3 threaded (heat-set) inserts in four mounts under the
//     deck. The mounts are only as deep as the LCD stack is high, so the
//     inserts are short ones (cyd_insert_len); the holes are blind and leave
//     a closed skin at the deck top. Press the inserts in from below.
//   * PHOTORESISTOR: it is on the front of the board beside the screen, under
//     the deck. A pocket under the deck clears it and a light hole above it
//     goes through to the top. Its position is taken from the manufacturer's
//     board image and must be checked on the board (cyd_ldr).
//   * microSD: the card edge of the board faces the user. That edge sits in
//     a groove in the inside of the front wall, so the slot is as close to
//     the outside as the wall allows; an opening in the wall is in line with
//     it. The board goes in tilted, front edge first.
//   * micro-USB: no access from outside (not required).
// Everything hangs from the deck, so it prints without support with the
// body upside down.
include <../config.scad>
use <../lib/util.scad>

// Mounts under the deck for the board's four screws.
module cyd_mount_add() {
    for (x = [-1, 1], y = [-1, 1]) zcyl(cyd_boss_d, z_pcb, deck_z + 0.01, [x * cyd_hole_dx / 2, cyd_y + y * cyd_hole_dy / 2]);
}

module cyd_mount_cut() {
    // opening for the LCD module, through the deck
    box([-cyd_lcd_l / 2 - lcd_side_clr, cyd_y - cyd_lcd_w / 2 - lcd_side_clr, deck_z - 1], [cyd_lcd_l / 2 + lcd_side_clr, cyd_y + cyd_lcd_w / 2 + lcd_side_clr, deck_top + 1]);
    // holes for the threaded inserts (blind: a skin stays at the top surface)
    for (x = [-1, 1], y = [-1, 1]) zcyl(cyd_insert_d, z_pcb - 1, z_pcb + cyd_insert_depth, [x * cyd_hole_dx / 2, cyd_y + y * cyd_hole_dy / 2]);
    // photoresistor: pocket under the deck and light hole to the top
    zcyl(ldr_pocket_d, z_pcb - 1, min(z_pcb + cyd_ldr_h + 0.5, deck_top - 0.8), ldr_xy);
    zcyl(ldr_hole_d, z_pcb, deck_top + 1, ldr_xy);
    // groove in the inside of the front wall for the board's front edge (and the parts on it)
    box([-cyd_pcb_l / 2 - 0.5, y_cav_front - front_seat, z_pcb - cyd_pcb_t - cyd_sd_h - 2.5], [cyd_pcb_l / 2 + 0.5, y_cav_front + 0.1, deck_z + 0.01]);
    // microSD: a rounded finger recess in the outside of the front wall, centred on the card,
    // so that it shows above the card as well as below. It stops under the deck: the board
    // and the screen are directly above the card.
    if (sd_front) intersection() {
        translate([sd_x, y_front - sd_scoop[0] + sd_scoop[1], sd_z]) sphere(r = sd_scoop[0], $fa = 3);
        box([sd_x - 30, y_front - 1, 0.8], [sd_x + 30, y_front + wall, deck_z - 0.3]);
    }
    // ... and its upper part, in the front edge of the deck: the same outline, but shallow,
    // because only a narrow strip of deck is in front of the screen there.
    if (sd_front) {
        rr = sqrt(2 * sd_scoop[0] * sd_scoop[1] - sd_scoop[1] * sd_scoop[1]);     // radius of the recess on the wall
        top_depth = 0.6;
        R = (rr * rr + top_depth * top_depth) / (2 * top_depth);
        intersection() {
            translate([sd_x, y_front - R + top_depth, sd_z]) sphere(r = R, $fa = 1.5);
            box([sd_x - 30, y_front - 1, deck_z - 0.3], [sd_x + 30, y_front + wall, deck_top + 1]);
        }
    }
    // microSD: opening in the front wall, when the card edge of the board faces the user
    if (sd_front) hull() {
        box([sd_x - sd_open[0] / 2, y_front + 0.6, sd_z - sd_open[1] / 2], [sd_x + sd_open[0] / 2, y_board_front + 0.1, min(sd_z + sd_open[1] / 2, deck_z - 0.6)]);
        box([sd_x - sd_open[0] / 2 - 1.5, y_front - 0.1, sd_z - sd_open[1] / 2 - 1.5], [sd_x + sd_open[0] / 2 + 1.5, y_front, min(sd_z + sd_open[1] / 2, deck_z - 0.6)]);
    }
}

// Stand-alone sample of the mounting area (also the coupon for the screen fit).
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
