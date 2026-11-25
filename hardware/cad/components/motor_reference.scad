// Reference only — one stepper motor as measured by the owner
// (hardware/models/stepper-motor/README.md). NEVER part of a printable export.
// Origin: centre of the mounting face, Z along the shaft.
include <../config.scad>
use <../lib/util.scad>

// flat_turn: direction of the flat ground on the shaft (it turns with the pinion).
module motor_reference(flat_turn = 0) {
    color("#3b3b3b") box([-motor_body / 2, -motor_body / 2, -motor_len], [motor_body / 2, motor_body / 2, 0]);
    color("#c9c9c9") zcyl(motor_boss_d, 0, motor_boss_h);
    color("#e6e6e6") difference() {
        zcyl(motor_shaft_d, 0, motor_boss_h + motor_shaft_len);
        // the flat the owner will grind (upper part of the shaft)
        if (motor_shaft_flat > 0) rotate(flat_turn) translate([motor_shaft_d / 2 - motor_shaft_flat, -5, motor_boss_h + motor_shaft_len - shaft_flat_len]) cube([5, 10, motor_shaft_len]);
    }
    // assumed mounting holes, shown as marks
    color("#ff3030") for (x = [-1, 1], y = [-1, 1])
        zcyl(motor_screw_d, -0.2, 0.05, [x * motor_hole_pitch / 2, y * motor_hole_pitch / 2]);
}

// A purchased 20-tooth GT2 pulley (placeholder size). Origin: lower end, on the shaft axis.
module motor_pulley_reference() {
    color("#b8bcc4") {
        zcyl(motor_pulley_od, 0, 1);
        zcyl(pd_motor - 0.76, 1, 1 + belt_w + 1.5);
        zcyl(motor_pulley_od, belt_w + 2.5, motor_pulley_len);
    }
}

// Closed belt between two pulleys (reference). p1/p2 = [x, y] centres.
module belt_reference(p1, d1, p2, d2, z, w) {
    color("#1a1a1a") translate([0, 0, z - w / 2]) linear_extrude(w) difference() {
        hull() { translate(p1) circle(d = d1 + 1.2); translate(p2) circle(d = d2 + 1.2); }
        hull() { translate(p1) circle(d = d1 - 1.2); translate(p2) circle(d = d2 - 1.2); }
    }
}

// Ball bearing (reference). Origin: centre of its lower face.
module bearing_reference(b = bearing) {
    color("#d0d4da") difference() { zcyl(b[1], 0, b[2]); zcyl(b[0], -1, b[2] + 1); }
}

motor_reference();
