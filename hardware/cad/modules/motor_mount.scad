// Sketch-O-Tron CAD — motor mounting (part of the main body).
//
// Each motor stands on the table on its rear face, shaft up, in a pocket of
// the body that is open at the bottom: motor bottom, toy back and body bottom
// are one plane. The motor is screwed by its face to the underside of the
// deck (low-head screws in counterbored slots, so nothing stands proud under
// the gears). The slots let the motor move +/- mesh_adjust toward the knob to
// set the gear mesh. To replace a motor: gear cover off, pinion off, four
// screws, and the motor drops out of the bottom.
//
// The hole pattern is a placeholder until it is measured (motor_hole_pitch).
include <../config.scad>
use <../lib/util.scad>

function motor_xy() = [motor_x, motor_y];
function mesh_dir() = [knob_x - motor_x, knob_y - motor_y] / drive_centre;   // unit vector motor -> knob

// Slot: a vertical hole elongated +/- mesh_adjust along the mesh direction.
module mesh_slot(d, z0, z1, pos) {
    u = mesh_dir();
    hull() for (s = [-1, 1]) zcyl(d, z0, z1, [pos[0] + s * u[0] * mesh_adjust, pos[1] + s * u[1] * mesh_adjust]);
}

// The pocket of the right-hand motor (cut from the body).
module motor_pocket() {
    box([motor_x - bay_half, y_cav_front, -1], [motor_x + bay_half, y_cav_rear, deck_z]);
}

// Openings in the deck above the right-hand motor.
module motor_deck_cuts() {
    m = motor_xy();
    mesh_slot(motor_boss_d + 0.8, deck_z - 1, deck_top + 1, m);
    for (h = motor_holes) {
        mesh_slot(screw_clear_d, deck_z - 1, deck_top + 1, [m[0] + h[0], m[1] + h[1]]);
        mesh_slot(screw_head_d + 0.4, deck_top - screw_head_h - 0.2, deck_top + 1, [m[0] + h[0], m[1] + h[1]]);
    }
}

// Ventilation slots in the outer wall beside the right-hand motor.
module motor_wall_vents() {
    for (y = [motor_y - 12 : vent_w + vent_gap : motor_y + 12])
        hull() for (z = [8, deck_z - 10]) translate([x_out - wall - 1, y, z]) rotate([0, 90, 0]) cylinder(d = vent_w, h = wall + 2);
}

// Opening for the motor's leads into the centre section (right side).
module motor_cable_port() {
    box([x_c - 0.1, y_cav_front + 1, -1], [x_c + wall + 0.1, y_cav_front + 1 + cable_port[0], cable_port[1]]);
}

difference() { box([motor_x - 26, motor_y - 26, deck_z], [motor_x + 26, motor_y + 26, deck_top]); motor_deck_cuts(); }
