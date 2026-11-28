// Sketch-O-Tron CAD — interference test between two solids of the assembly.
// build.py renders intersection(a, b) for every pair it lists and measures
// the volume; (near) zero means the two do not collide.
include <../config.scad>
use <util.scad>
use <../modules/main_bridge.scad>
use <../modules/transmission.scad>
use <../modules/electronics_compartment.scad>
use <../modules/access_panels.scad>
use <../modules/clamp_system.scad>
use <../components/etch_reference.scad>
use <../components/cyd_reference.scad>
use <../components/motor_reference.scad>
use <../components/barrel_jack_reference.scad>
use <../components/switch_reference.scad>

a = "body";
b = "motor";
u = [knob_x - motor_x, knob_y - motor_y] / drive_centre;

module solid(n) {
    if (n == "body") main_body();
    else if (n == "base") base_plate();
    else if (n == "knob_gear") translate([knob_x, knob_y]) rotate(knob_gear_turn()) knob_gear();
    else if (n == "pinion") translate([motor_x, motor_y]) rotate(pinion_turn()) motor_pinion();
    else if (n == "pinion_turned") translate([motor_x, motor_y]) rotate(pinion_turn() + 180 / z_pinion * 0.5) motor_pinion();
    else if (n == "knob_gear_turned") translate([knob_x, knob_y]) rotate(knob_gear_turn() - 180 / z_knob * 0.5) knob_gear();
    else if (n == "gear_cover") gear_cover();
    else if (n == "pinion_cap") translate([motor_x, motor_y]) pinion_cap();
    else if (n == "toy") etch_reference(1);
    else if (n == "toy_lifted") translate([0, 0, eas_ridge_h]) etch_reference(1);     // as it rides over a jaw's pad
    else if (n == "body_lifted") translate([0, 0, eas_ridge_h]) main_body();          // lifted with it
    // the body pushed a little further than the lock foot allows: each must hit the clamp (REQ-CHAT-20261127-001)
    else if (n == "body_up") translate([0, 0, lock_gap + 0.2]) main_body();
    else if (n == "body_fwd") translate([0, -(lock_y_clr + 0.2), 0]) main_body();
    else if (n == "body_back") translate([0, lock_y_clr + 0.2, 0]) main_body();
    else if (n == "body_out") translate([spine_in - (clamp_axis_in + side_clr + rail_t) + 0.2, 0, 0]) main_body();
    else if (n == "frame_clamped") at_clamp() frame_at("clamped");
    else if (n == "frame_at_ear") at_clamp() translate([0, 0.1, 0]) frame_at("clamped");   // where it really stops: against the rear tip of the ear, which reaches 0.06 mm past clamp_y - frame_w / 2
    else if (n == "frame_released") at_clamp() frame_at("released");
    else if (n == "frame_mid") at_clamp() frame_at("mid");
    else if (n == "screw_clamped") at_clamp() screw_at("clamped");
    else if (n == "screw_released") at_clamp() screw_at("released");
    else if (n == "screw_pulled") at_clamp() translate([0, 0, 1.0]) screw_at("released");   // pulled 1 mm further out of the hanging foot: must hit it
    else if (n == "foot_clamped") at_clamp() foot_at("clamped");
    else if (n == "foot_at_ear") at_clamp() translate([0, 0.1, 0]) foot_at("clamped");    // with the frame stopped against the ear
    else if (n == "foot_released") at_clamp() foot_at("released");
    else if (n == "foot_mid") at_clamp() foot_at("mid");
    else if (n == "frame_off") at_clamp() frame_at("off");
    else if (n == "motor") translate([motor_x, motor_y, deck_z]) motor_reference(pinion_turn());
    else if (n == "cyd") translate([0, cyd_y, z_pcb]) rotate(cyd_flip ? 180 : 0) cyd_reference();
    else if (n == "switch") translate([switch_x, y_front, switch_z]) rotate([90, 0, 0]) switch_reference();
    else if (n == "jack") translate([jack_x, y_front, jack_z]) rotate(-90) barrel_jack_reference(wall);
    else assert(false, str("unknown solid ", n));
}

intersection() { solid(a); solid(b); }
