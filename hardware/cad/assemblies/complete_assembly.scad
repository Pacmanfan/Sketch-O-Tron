// Sketch-O-Tron CAD — the complete assembly (revision 2).
//
// assembly(e, ref, what, lift, covers):
//   e      0 assembled .. 1 exploded
//   ref    show the reference objects (toy, board, motors, jack, switch — never exported)
//   what   "all" or a detail: "gear_left", "gear_right", "cyd", "power"
//   lift   the attachment raised above its seated position (installation view)
//   covers show the gear covers and shaft caps
include <../config.scad>
use <../lib/util.scad>
use <../modules/main_bridge.scad>
use <../modules/motor_mount.scad>
use <../modules/transmission.scad>
use <../modules/electronics_compartment.scad>
use <../modules/access_panels.scad>
use <../modules/retention_system.scad>
use <../modules/clamp_system.scad>
use <../components/etch_reference.scad>
use <../components/cyd_reference.scad>
use <../components/motor_reference.scad>
use <../components/barrel_jack_reference.scad>
use <../components/switch_reference.scad>

module drive_side(s, e, ref, covers) {
    mirror([s > 0 ? 0 : 1, 0, 0]) {
        translate([knob_x, knob_y, e * 30]) rotate(knob_gear_turn()) knob_gear();
        translate([motor_x, motor_y, e * 45]) rotate(pinion_turn()) motor_pinion();
        if (covers) {
            translate([0, 0, e * 70]) gear_cover();
            translate([motor_x, motor_y, e * 90]) pinion_cap();
        }
        if (ref) translate([motor_x, motor_y, deck_z - e * 50]) motor_reference(pinion_turn());
    }
}

// Cuts its children at the plane of the right-hand screw axis (section views).
module sect(on) {
    if (on) intersection() { children(); box([toy_side - 60, clamp_y, -5], [clamp_x + frame_x1 + 60, clamp_y + 200, 160]); }
    else children();
}

// One clamp, at the right-hand (s = 1) or left-hand (s = -1) side.
// state: "clamped", "released" (screw back, frame on the table) or "off" (drawn clear of the toy).
// e > 0 pulls the parts apart the way they are assembled: nut block out of the window's side,
// screw upward, pad and key downward; out moves the whole clamp away from the toy.
// cut: show it cut through the screw axis.
module clamp_unit(state = "clamped", e = 0, cut = false, s = 1, out = 0) {
    color(c_frame) sect(cut) at_clamp(s) translate([out, 0, 0]) frame_at(state);
    color(c_nut) sect(cut) at_clamp(s) translate([out, -e * 48, 0]) nut_at(state);
    color(c_screw) sect(cut) at_clamp(s) translate([out, 0, e * 50]) screw_at(state);
    color(c_pad) sect(cut) at_clamp(s) translate([out, 0, -e * 26]) pad_at(state);
    color(c_key) sect(cut) at_clamp(s) translate([out, e * 34, -e * 26]) key_at(state);
}

// The attachment alone (everything that is lifted on and off the toy).
module attachment(e = 0, ref = true, covers = true, sides = [-1, 1], clamps = "clamped") {
    main_body();
    translate([0, 0, -e * 30]) base_plate();
    for (s = sides) drive_side(s, e, ref, covers);
    for (s = sides) clamp_unit(clamps, e, false, s, e * 70);
    if (ref) {
        translate([0, cyd_y, z_pcb - e * 18]) rotate(cyd_flip ? 180 : 0) cyd_reference();
        translate([jack_x, y_front - e * 25, jack_z]) rotate(-90) barrel_jack_reference(wall);
        translate([switch_x, y_front - e * 25, switch_z]) rotate([90, 0, 0]) switch_reference();
    }
}

module assembly(e = 0, ref = true, what = "all", lift = 0, covers = true, clamps = clamp_state) {
    if (ref) etch_reference();
    install_arrows(lift);
    translate([0, 0, lift]) {
        if (what == "gear_left") attachment(e, ref, false, [-1, 1], clamps);
        else if (what == "gear_right") attachment(e, ref, false, [-1, 1], clamps);
        else attachment(e, ref, covers, [-1, 1], lift > 0 ? "off" : clamps);
    }
}

// Section through the right-hand clamp at the screw axis, seen from the user's side
// (X to the right, Z up): knob, screw, nut block in the frame's window, pad in its
// seat in the shoe strip, the toy, and the jaw under it. The red arrows are the two
// clamping forces on the toy.
module clamp_section(state = "clamped") {
    color(c_body) sect(true) main_body();
    clamp_unit(state, 0, true);
    color("#e8a39c") sect(true) etch_reference(1);
    color("#e03131") translate([clamp_x, clamp_y - 0.5, 0]) {
        translate([0, 0, z_back + 1.5]) rotate([90, 0, 0]) linear_extrude(1) force_arrow2d();                     // jaw pushes up
        translate([0, 0, z_face - 1.5]) rotate([90, 0, 0]) linear_extrude(1) rotate(180) force_arrow2d();         // shoe presses down
    }
}
module force_arrow2d() { polygon([[-1.2, 0], [1.2, 0], [1.2, 6], [3.2, 6], [0, 10.5], [-3.2, 6], [-1.2, 6]]); }

assembly(explode, true, "all", install_lift);
