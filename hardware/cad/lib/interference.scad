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
use <../modules/name_label.scad>

a = "body";
b = "motor";
lbl = "";     // name_label: the lettering option ("" = label_option)
s_test = 0;   // frame_s, foot_s, body_s, toy_s: how far the frame is short of home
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
    // the body pushed 0.2 mm further than the clamp frame allows: each must hit it (REQ-CHAT-20261128-001)
    else if (n == "body_up") translate([0, 0, key_z_clr + 0.2]) main_body();
    else if (n == "body_fwd") translate([0, -(key_y_clr + 0.2), 0]) main_body();
    else if (n == "body_back") translate([0, key_y_clr + 0.2, 0]) main_body();
    else if (n == "body_out") translate([spine_gap + 0.2, 0, 0]) main_body();
    // the frame sliding on: s mm short of home, with the toy and the body raised as far as the jaw's pad lifts them there
    else if (n == "frame_s") at_clamp() frame_at_s(s_test);
    else if (n == "foot_s") at_clamp() translate([s_test, 0, foot_z("released")]) pressure_foot();
    else if (n == "body_s") translate([0, 0, ride_lift(s_test)]) main_body();
    else if (n == "toy_s") translate([0, 0, ride_lift(s_test)]) etch_reference(1);
    // gear cover, revision 4 (REQ-CHAT-20261130-001): locked, moved 0.2 mm beyond its gaps it must hit the body, except
    // backward (+Y), where the cap's hollow must hit the pinion's hub; set cover_slide back it must pass the slots
    else if (n == "cover_up") translate([0, 0, 0.2]) gear_cover();
    else if (n == "cover_fwd") translate([0, -(cover_leg_clr + 0.2), 0]) gear_cover();
    else if (n == "cover_left") translate([-(cover_leg_clr + 0.2), 0, 0]) gear_cover();
    else if (n == "cover_right") translate([cover_leg_clr + 0.2, 0, 0]) gear_cover();
    else if (n == "cover_cap_back") translate([0, cover_lock_play + 0.2, 0]) { gear_cover(); translate([motor_x, motor_y]) pinion_cap(); }
    else if (n == "cover_slid") translate([0, cover_slide * s_test, 0]) gear_cover();
    else if (n == "cover_slid_up") translate([0, cover_slide, 3]) gear_cover();
    else if (n == "pinion_up") translate([0, 0, cap_bore_top - (gear_top + pinion_hub_h) + 0.2]) solid("pinion");
    else if (n == "knob_gear_up") translate([knob_x, knob_y, 0.55]) rotate(knob_gear_turn()) knob_gear();
    else if (n == "frame_clamped") at_clamp() frame_at("clamped");
    else if (n == "frame_released") at_clamp() frame_at("released");
    else if (n == "frame_mid") at_clamp() frame_at("mid");
    else if (n == "screw_clamped") at_clamp() screw_at("clamped");
    else if (n == "screw_released") at_clamp() screw_at("released");
    else if (n == "screw_pulled") at_clamp() translate([0, 0, 1.0]) screw_at("released");   // pulled 1 mm further out of the hanging foot: must hit it
    else if (n == "foot_clamped") at_clamp() foot_at("clamped");
    else if (n == "foot_released") at_clamp() foot_at("released");
    else if (n == "foot_mid") at_clamp() foot_at("mid");
    else if (n == "frame_off") at_clamp() frame_at("off");
    else if (n == "motor") translate([motor_x, motor_y, deck_z]) motor_reference(pinion_turn());
    else if (n == "cyd") translate([0, cyd_y, z_pcb]) rotate(cyd_flip ? 180 : 0) cyd_reference();
    else if (n == "switch") translate([switch_x, y_front, switch_z]) rotate([90, 0, 0]) switch_reference();
    // name label on the front wall (REQ-CHAT-20261201-001), and what it must keep clear of
    else if (n == "name_label") name_label_mounted(lbl == "" ? label_option : lbl);
    else if (n == "name_label_high") translate([0, 0, 2.0]) solid("name_label");     // 2 mm higher, more than any option's room: must meet the keep-out
    else if (n == "label_keepout") label_keepout();
    else if (n == "jack") translate([jack_x, y_front, jack_z]) rotate(-90) barrel_jack_reference(wall);
    else assert(false, str("unknown solid ", n));
}

intersection() { solid(a); solid(b); }
