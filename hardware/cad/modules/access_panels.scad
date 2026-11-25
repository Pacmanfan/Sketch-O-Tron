// Sketch-O-Tron CAD — removable covers.
//
//   console_rear_cover  closes the back of the console: access to the CYD
//                       connectors and wiring (four screws, reachable with
//                       the attachment on the toy)
//   shoulder_cover      closes the centre section beside the console (two
//                       screws each): access to the electronics tray ends
//   belt_cover          closes a drive: belt, pulleys and motor screws
// The motor bays are serviced by lifting the drive plate (motor_mount.scad);
// the console itself comes off with four screws from underneath.
//
// Print: all flat, outside face on the bed, no supports.
include <../config.scad>
use <../lib/util.scad>

module console_rear_cover() {
    color(c_panel) difference() {
        box([-console_half_w, y_shell_rear, z_rim], [console_half_w, y_wall_face, console_top]);
        for (s = [-1, 1]) {
            translate([s * cover_lug_x, y_wall_face + 1, cover_lug_z]) rotate([90, 0, 0]) cylinder(d = screw_clear_d, h = skin + 2);
            translate([s * ear_x, y_wall_face + 1, ear_z]) rotate([90, 0, 0]) cylinder(d = screw_clear_d, h = skin + 2);
        }
        // ventilation: rows of slots above the toy's front face
        for (z = [z_face + 10 : vent_w + vent_gap : console_top - 16])
            hull() for (x = [-1, 1]) translate([x * (console_half_w - 22), y_wall_face + 1, z]) rotate([90, 0, 0]) cylinder(d = vent_w, h = skin + 2);
    }
}

// Right-hand shoulder cover; the left one is the same part turned around.
module shoulder_cover() {
    color(c_panel) difference() {
        box([console_half_w + fit_clr, y_front, z_rim], [x_bay_in - fit_clr, y_wall_face, z_rim + skin]);
        for (y = shoulder_y) zcyl(screw_clear_d, z_rim - 1, z_rim + skin + 1, [shoulder_x, y]);
        vent_slots_y([console_half_w + 4, shoulder_y[0] + 8], [x_bay_in - 4, shoulder_y[1] - 8], z_rim - 1, z_rim + skin + 1, vent_w, vent_gap);
    }
}

// Belt cover of the right side (the left one is its mirror image only in the
// screw positions, which are symmetric: the same part fits both sides).
module belt_cover() {
    color(c_cover) difference() {
        union() {
            difference() {
                rbox([x_bay_in, y_front, plate_top], [x_out, y_drive_end, cover_top], corner_r);
                rbox([x_bay_in + skin, y_front + skin, plate_top - 1], [x_out - skin, y_drive_end - skin, cover_top - skin], corner_r - skin);
            }
            for (p = belt_cover_screws) zcyl(8.5, plate_top, cover_top - 0.01, [knob_x + p[0], p[1]]);
        }
        for (p = belt_cover_screws) {
            zcyl(screw_clear_d, plate_top - 1, cover_top + 1, [knob_x + p[0], p[1]]);
            zcyl(6.2, plate_top + 5, cover_top + 1, [knob_x + p[0], p[1]]);
        }
    }
}

console_rear_cover();
