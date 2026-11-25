// Sketch-O-Tron CAD — the console: enclosure and bezel of the CYD.
//
// A wedge that stands on the centre section of the bridge. Its front face
// leans back by display_tilt from vertical and is the bezel:
//   * the opening shows the active area; the LCD sits lcd_gap BEHIND the
//     bezel, so nothing presses on the panel or the touch surface;
//   * the board is screwed by its four PCB holes (manufacturer drawing) to
//     stand-offs on the back of the bezel;
//   * the microSD edge of the board is the upper edge (cyd_flip): the card is
//     reached through a well in the console top;
//   * the micro-USB plug enters through an opening in one side wall, above
//     the shoulder cover. The motor housing is close: a right-angle plug is
//     needed (documentation/design_notes.md, clearance report);
//   * the power switch sits in the top, behind the screen (power_switch.scad).
// The rear is open and closed by the rear cover (access_panels.scad). Four
// screws from underneath the bridge hold the console.
//
// Print: bezel face down on the bed; the stand-offs then print upright and
// every wall leans at most 30 degrees. No supports (print_guide.md).
include <../config.scad>
use <../lib/util.scad>
use <power_switch.scad>

cw = console_half_w;

// Children are placed in the frame of the tilted face: x = X, y = up the slope, z = out of the face.
module face_frame() {
    translate([0, y_front, z_rim]) rotate([90 - display_tilt, 0, 0]) children();
}
// Half space behind a plane parallel to the face (n <= limit).
module behind_face(limit) { face_frame() box([-500, -500, -500], [500, 500, limit]); }

module console_wedge(half = cw) {
    rotate([90, 0, 90]) linear_extrude(2 * half, center = true)
        polygon([[y_front, z_rim], [face_y(face_len, 0), console_top], [y_shell_rear, console_top], [y_shell_rear, z_rim]]);
}

// A lug on a side wall that prints without support when the bezel is on the
// bed: the block is joined to the wall by a 45 degree wedge on its underside.
module wall_lug(s, a, b) {   // s = side, a..b = block corners with X given as distance from the inner wall face
    w = abs(b[0] - a[0]);
    xw = s * (cw - skin);
    v = [0, -cos(display_tilt) * w, sin(display_tilt) * w];   // "down" on the printer
    intersection() {
        hull() {
            box([xw - s * a[0], a[1], a[2]], [xw - s * b[0], b[1], b[2]]);
            translate(v) box([xw, a[1], a[2]], [xw - s * 0.1, b[1], b[2]]);
        }
        console_wedge(cw - 0.01);
        box([-500, -500, z_rim], [500, 500, 500]);
    }
}

usb_u = face_c + flip * cyd_usb_offset;                       // USB centre up the slope
usb_n = pcb_n - cyd_pcb_t - cyd_usb_h / 2;                    // and behind the face
sd_n  = pcb_n - cyd_pcb_t - cyd_sd_h / 2;                     // plane of the microSD card
sd_u  = (console_top - skin - z_rim - sd_n * sin(display_tilt)) / cos(display_tilt);   // where it meets the console top
sd_y  = face_y(sd_u, sd_n);

module console_shell() {
    assert(sd_up, "cyd_flip puts the microSD edge at the bottom of the console, where a card cannot be reached; not supported");
    color(c_console) difference() {
        union() {
            difference() {
                console_wedge();
                // inside: everything behind the bezel, below the top and between the side walls
                intersection() {
                    behind_face(-bezel_t);
                    box([-(cw - skin), -500, z_rim - 1], [cw - skin, 500, console_top - skin]);
                }
            }
            // PCB stand-offs
            face_frame() for (x = [-1, 1], y = [-1, 1])
                zcyl(7, pcb_n, -bezel_t + 0.01, [x * cyd_hole_dx / 2, face_c + y * cyd_hole_dy / 2]);
            for (s = [-1, 1]) {
                // front screw lugs: they grow out of the bezel
                intersection() {
                    box([s * (cw - skin - 9), y_front, z_rim], [s * (cw - skin + 0.01), y_front + 20, z_rim + 30]);
                    face_frame() box([-500, -20, -13], [500, min(14, face_c - cyd_pcb_w / 2 - 1.5), -bezel_t + 0.01]);
                }
                // rear screw lugs and the lugs for the rear cover
                wall_lug(s, [0, con_boss_yr - 4.5, z_rim], [9, con_boss_yr + 4.5, z_rim + 7]);
                wall_lug(s, [0, y_shell_rear - 9, console_top - skin - 9], [8, y_shell_rear, console_top - skin + 0.01]);
            }
        }
        // bezel opening, widening outward
        face_frame() translate([flip * cyd_active_dx, face_c, 0]) hull() {
            box([-cyd_active_l / 2 - view_margin, -cyd_active_w / 2 - view_margin, -bezel_t - 0.1],
                [cyd_active_l / 2 + view_margin, cyd_active_w / 2 + view_margin, -bezel_t]);
            box([-cyd_active_l / 2 - view_margin - 1.2, -cyd_active_w / 2 - view_margin - 1.2, 0],
                [cyd_active_l / 2 + view_margin + 1.2, cyd_active_w / 2 + view_margin + 1.2, 0.1]);
        }
        // stand-off pilots (stop short of the visible face)
        face_frame() for (x = [-1, 1], y = [-1, 1])
            zcyl(screw_pilot_d, pcb_n - 1, -0.8, [x * cyd_hole_dx / 2, face_c + y * cyd_hole_dy / 2]);
        // console screws (from underneath)
        for (s = [-1, 1], y = [con_boss_yf, con_boss_yr]) zcyl(screw_pilot_d, z_rim - 1, z_rim + 6.5, [s * con_boss_x, y]);
        // rear cover screws
        for (s = [-1, 1]) translate([s * cover_lug_x, y_shell_rear + 1, cover_lug_z]) rotate([90, 0, 0]) cylinder(d = screw_pilot_d, h = 9);
        // micro-USB opening in the side wall
        face_frame() box([usb_side * (cw - skin - 1), usb_u - usb_open[0] / 2, usb_n - usb_open[1] / 2],
                         [usb_side * (cw + 1), usb_u + usb_open[0] / 2, usb_n + usb_open[1] / 2]);
        // microSD well in the top
        box([sd_x_mid - sd_well[0] / 2, sd_y - 3, console_top - skin - 1], [sd_x_mid + sd_well[0] / 2, sd_y - 3 + sd_well[1], console_top + 1]);
        switch_cutout();
    }
}

// The console turned into its printing position (bezel on the bed).
module console_shell_print() {
    rotate([180, 0, 0]) rotate([-(90 - display_tilt), 0, 0]) translate([0, -y_front, -z_rim]) console_shell();
}

console_shell();
