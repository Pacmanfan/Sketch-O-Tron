// Sketch-O-Tron CAD — motor mounting: the DRIVE PLATE of one side.
//
// One flat plate per side carries BOTH ends of the transmission: the motor
// hangs under it by its face (slotted holes: +/- motor_adjust for belt
// tension and alignment), and the knob spindle runs in a ball bearing in the
// part of the plate that reaches over the toy's knob. The belt or gear force
// is therefore closed inside the plate; the toy's knob only sees torque.
// Two stop posts under the plate rest on the toy's front face.
//
// The motor comes out together with its plate (four screws), so a motor can
// be replaced without touching the bridge, and a plate for a different motor
// is a small reprint. The motor's hole pattern is a placeholder until it is
// measured (config.scad, motor_hole_pitch).
//
// Print: upside down (top face on the bed), no supports.
include <../config.scad>
use <../lib/util.scad>

// Motor axis of one side in the right-hand frame (side = +1 right, -1 left).
function motor_xy(side) = let (o = side > 0 ? motor_offset_r : [-motor_offset_l[0], motor_offset_l[1]]) [knob_x + o[0], motor_y + o[1]];
// Idler position of the gear option (between pinion and knob gear, in line).
function idler_xy(side) = let (m = motor_xy(side), d = gear_module * (gear_z_motor + gear_z_idler) / 2, L = norm([knob_x - m[0], knob_y - m[1]]))
    [m[0] + (knob_x - m[0]) * d / L, m[1] + (knob_y - m[1]) * d / L];

// The plate of the right side in world coordinates; side = -1 builds the left one (a mirror image).
module drive_plate(side = 1) {
    m = motor_xy(side);
    color(c_plate) mirror([side > 0 ? 0 : 1, 0, 0]) difference() {
        union() {
            rbox([x_bay_in, y_front, plate_z], [x_out, y_drive_end, plate_top], corner_r);
            // shroud around the knob drive (three sides, stiffens the overhang)
            difference() {
                rbox([x_bay_in, y_wall_face + 1.5, skirt_z], [x_out, y_drive_end, plate_z + 0.01], corner_r);
                rbox([x_bay_in + skin, y_wall_face - 10, skirt_z - 1], [x_out - skin, y_drive_end - skin, plate_z + 1], corner_r - skin);
            }
            // stops on the toy's front face
            for (p = stop_posts) zcyl(stop_post_d, z_stop, plate_z + 0.01, [knob_x + p[0], knob_y + p[1]]);
        }
        // motor: boss and four screws, slotted along Y
        yslot(motor_boss_d + 0.8, motor_adjust, plate_z - 1, plate_top + 1, m);
        for (x = [-1, 1], y = [-1, 1])
            yslot(screw_clear_d, motor_adjust, plate_z - 1, plate_top + 1, [m[0] + x * motor_hole_pitch / 2, m[1] + y * motor_hole_pitch / 2]);
        // knob spindle bearing: pressed in from above, resting on a lip
        zcyl(bearing[1] + 2 * press_clr, plate_top - bearing[2], plate_top + 1, [knob_x, knob_y]);
        translate([knob_x, knob_y, plate_z - 0.01]) cylinder(d1 = bearing[1] - 1, d2 = bearing[1] - 3, h = plate_t - bearing[2] + 0.02);
        // screws into the bridge
        for (s = [-1, 1]) {
            zcyl(screw_clear_d, plate_z - 1, plate_top + 1, [knob_x + s * plate_front[0], plate_front[1]]);
            zcyl(screw_clear_d, plate_z - 1, plate_top + 1, [knob_x + s * plate_rear[0], plate_rear[1]]);
        }
        // pilot holes for the belt cover screws
        for (p = belt_cover_screws) zcyl(screw_pilot_d, plate_top - plate_t + 0.6, plate_top + 1, [knob_x + p[0], p[1]]);
        // gear option: hole for the idler's M5 axle
        if (transmission == "gear") zcyl(5.2, plate_z - 1, plate_top + 1, idler_xy(side));
    }
}

// TPU cap for a stop post (optional; with use_pads = false the posts reach the toy directly).
module stop_cap() {
    color(c_pad) difference() {
        zcyl(stop_post_d + 2.4, 0, pad_t + 4);
        zcyl(stop_post_d + 0.1, pad_t, pad_t + 5);
    }
}

drive_plate(1);
