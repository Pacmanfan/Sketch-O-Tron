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

// The attachment alone (everything that is lifted on and off the toy).
module attachment(e = 0, ref = true, covers = true, sides = [-1, 1]) {
    main_body();
    translate([0, 0, -e * 30]) base_plate();
    for (s = sides) drive_side(s, e, ref, covers);
    if (ref) {
        translate([0, cyd_y, z_pcb - e * 18]) rotate(cyd_flip ? 180 : 0) cyd_reference();
        translate([jack_x, y_front - e * 25, jack_z]) rotate(-90) barrel_jack_reference(wall);
        translate([switch_x, y_front - e * 25, switch_z]) rotate([90, 0, 0]) switch_reference();
    }
}

module assembly(e = 0, ref = true, what = "all", lift = 0, covers = true) {
    if (ref) etch_reference();
    install_arrows(lift);
    translate([0, 0, lift]) {
        if (what == "gear_left") attachment(e, ref, false);
        else if (what == "gear_right") attachment(e, ref, false);
        else attachment(e, ref, covers);
    }
}

assembly(explode, true, "all", install_lift);
