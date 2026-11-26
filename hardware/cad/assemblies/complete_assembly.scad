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
use <../components/clamp_hardware_reference.scad>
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

// Cuts its children at the plane of the right-hand pivot axle (section views).
module sect(on) {
    if (on) intersection() { children(); box([toy_side - 45, clamp_y, -5], [tower_x1 + 52, clamp_y + 200, 80]); }
    else children();
}

// One clamp (right side, in place). state: "locked", "closed" (arm in, lever released) or "open".
// e > 0 pulls the parts apart: arm and bolt downward, the lock parts out of the tower's side.
// cut: show it cut through the pivot axle.
module clamp_unit(state = "locked", e = 0, ref = true, cut = false) {
    lift = clamp_lift(state);
    o = [pivot_x, clamp_y, 0];
    color(c_tower) sect(cut) translate([0, 0, e * 14]) clamp_tower();
    color(c_arm) sect(cut) translate(o + [0, 0, lift - e * 22]) rotate(clamp_swing(state)) swing_arm();
    color(c_cam) sect(cut) translate(o + [e * 26, 0, 0]) cam_plate();
    color(c_lever) sect(cut) translate(o + [e * 44, 0, lift + e * 10]) rotate(clamp_lever(state)) lock_lever();
    if (ref) {
        color("#9aa3ad") sect(cut) translate(o + [0, 0, lift - e * 44]) rotate(clamp_swing(state)) pivot_bolt_reference();
        color("#c8ced6") sect(cut) translate(o + [e * 44, 0, lift + e * 20]) pivot_washer_reference();
        color("#7d8791") sect(cut) translate(o + [e * 44, 0, lift + e * 28]) pivot_nut_reference();
        color("#9aa3ad") for (p = tower_screws) sect(cut) translate([p[0], p[1], e * 32]) tower_screw_reference();
    }
}

// The attachment alone (everything that is lifted on and off the toy).
module attachment(e = 0, ref = true, covers = true, sides = [-1, 1], clamps = "locked") {
    main_body();
    translate([0, 0, -e * 30]) base_plate();
    for (s = sides) drive_side(s, e, ref, covers);
    for (s = sides) mirror([s > 0 ? 0 : 1, 0, 0]) clamp_unit(clamps, e, ref);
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
        else attachment(e, ref, covers, [-1, 1], lift > 0 ? "open" : clamps);
    }
}

// Section through the right-hand clamp at the pivot axle, seen from the user's side
// (X to the right, Z up): shoe above, hook below, the toy between them. The red
// arrows are the two clamping forces.
module clamp_section(state = "locked") {
    color(c_body) sect(true) main_body();
    clamp_unit(state, 0, true, true);
    color("#e8a39c") sect(true) etch_reference(1);
    color("#e03131") translate([toy_side - hook_reach / 2 - 1, clamp_y - 0.5, 0]) {
        translate([0, 0, z_back + 1.5]) rotate([90, 0, 0]) linear_extrude(1) force_arrow2d();                     // hook pulls up
        translate([0, 0, z_face - 1.5]) rotate([90, 0, 0]) linear_extrude(1) rotate(180) force_arrow2d();         // shoe presses down
    }
}
module force_arrow2d() { polygon([[-1.2, 0], [1.2, 0], [1.2, 6], [3.2, 6], [0, 10.5], [-3.2, 6], [-1.2, 6]]); }

assembly(explode, true, "all", install_lift);
