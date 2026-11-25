// Sketch-O-Tron CAD — motor mounting (part of the main body). No screws.
//
// Each motor stands on the table on its rear face, shaft up, in a pocket of
// the body that is open at the bottom: motor bottom, toy back and body bottom
// are one plane.
//   * CENTRING: the motor's round boss sits in a close bore of the deck. The
//     boss is concentric with the shaft, so this fixes the gear centre
//     distance.
//   * TURNING: the square body sits in a square pocket; crush ribs on the
//     pocket walls take up the clearance so the motor cannot rock.
//   * FALLING OUT: the pinion is larger than the deck bore and is fixed on
//     the shaft above the deck, so the motor hangs from its own pinion when
//     the attachment is lifted. On the table the motor stands on the table
//     and the pinion clears the deck by gear_lift.
// To replace a motor: gear cover off, loosen the pinion's clamping screw, pull the
// pinion, and the motor drops out underneath.
// There is no mesh adjustment any more: the centre distance is the printed
// one. Tune gear_backlash with the gear-mesh coupon instead.
include <../config.scad>
use <../lib/util.scad>

function motor_xy() = [motor_x, motor_y];

// The pocket of the right-hand motor (cut from the body).
module motor_pocket() {
    box([motor_x - bay_half, y_cav_front, -1], [motor_x + bay_half, y_cav_rear, deck_z]);
}

// Crush ribs on the pocket walls and a rib wall in front of the motor (added to the body).
module motor_pocket_ribs() {
    r = 0.8;
    off = bay_half + r - bay_clr - bay_rib;      // rib centre from the motor axis
    for (s = [-1, 1], d = [-12, 12]) {
        zcyl(2 * r, 6, deck_z + 0.01, [motor_x + s * off, motor_y + d]);     // side walls
        hull() for (e = [0, 2]) zcyl(2 * r, 6, deck_z + 0.01, [motor_x + d, motor_y + off + e]);   // behind the motor, joined to the rear wall
    }
    // the pocket is longer than the motor (lead space in front): two posts stop the motor's front face
    for (d = [-12, 12]) hull() {
        zcyl(2 * r, 6, deck_z + 0.01, [motor_x + d, motor_y - off]);
        zcyl(2 * r, 6, deck_z + 0.01, [motor_x + d, motor_y - off - 3]);
    }
}

// Bore in the deck for the motor's boss and shaft.
module motor_deck_cuts() {
    zcyl(motor_boss_d + 2 * boss_clr, deck_z - 1, deck_top + 1, motor_xy());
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
