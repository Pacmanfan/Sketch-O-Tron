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
use <../modules/main_body_r3.scad>
use <../modules/motor_mount.scad>
use <../modules/transmission.scad>
use <../modules/electronics_compartment.scad>
use <../modules/access_panels.scad>
use <../modules/retention_system.scad>
use <../modules/clamp_system.scad>
use <../modules/name_label.scad>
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
    if (on) intersection() { children(); box([toy_side - 60, clamp_y, -5], [clamp_x + frame_x1 + 60, clamp_y + 200, 130]); }
    else children();
}

// One clamp, at the right-hand (s = 1) or left-hand (s = -1) side.
// state: "clamped", "released" (screw back) or "off" (drawn clear of the toy).
// e > 0 pulls the parts apart the way they are assembled: screw upward, foot downward (it is screwed on); out moves the whole clamp away from the toy.
// cut: show it cut through the screw axis.
module clamp_unit(state = "clamped", e = 0, cut = false, s = 1, out = 0) {
    color($section ? p_frame : c_frame) sect(cut) at_clamp(s) translate([out, 0, 0]) frame_at(state);
    color($section ? p_screw : c_screw) sect(cut) at_clamp(s) translate([out, 0, e * 34]) screw_at(state);
    color($section ? p_foot : c_foot) sect(cut) at_clamp(s) translate([out, 0, -e * 16]) foot_at(state);
}

// The attachment alone (everything that is lifted on and off the toy).
module attachment(e = 0, ref = true, covers = true, sides = [-1, 1], clamps = "clamped") {
    r3 = $body_rev == 3;                                 // the revision 3 concept: its front face is r3_nose further forward
    nose = r3 ? -r3_nose : 0;
    if (r3) main_body_r3(); else main_body();
    translate([0, nose - e * 20, 0]) name_label_mounted();     // glued to the front wall (REQ-CHAT-20261201-001)
    translate([0, 0, -e * 30]) base_plate();
    for (s = sides) drive_side(s, e, ref, covers);
    for (s = sides) clamp_unit(clamps, e, false, s, e * 70);
    if (ref) {
        translate([0, cyd_y, z_pcb - e * 18]) rotate(cyd_flip ? 180 : 0) cyd_reference();
        translate([jack_x, y_front + nose - e * 25, jack_z]) rotate(-90) barrel_jack_reference(wall);
        translate([switch_x, y_front + nose - e * 25, switch_z]) rotate([90, 0, 0]) switch_reference();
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
// (X to the right, Z up): knob, screw, the thread in the riser, the foot screwed
// onto the screw's head and standing on the toy, the jaw's pad under the toy inside
// its ridge, and the body's side rail under the frame's shoulder. The red arrows are the two clamping forces.
module clamp_section(state = "clamped") {
    $section = true;                                     // a colour per part (config.scad)
    color(p_body) sect(true) main_body();
    clamp_unit(state, 0, true);
    color("#e8a39c") sect(true) etch_reference(1);
    color("#e03131") translate([clamp_x, clamp_y - 0.5, 0]) {
        translate([0, 0, toy_lift + jaw_pad_h + 1.5]) rotate([90, 0, 0]) linear_extrude(1) force_arrow2d();       // the jaw's pad pushes up
        translate([0, 0, z_face - 1.5]) rotate([90, 0, 0]) linear_extrude(1) rotate(180) force_arrow2d();         // foot presses down
    }
}
module force_arrow2d() { polygon([[-1.2, 0], [1.2, 0], [1.2, 6], [3.2, 6], [0, 10.5], [-3.2, 6], [-1.2, 6]]); }

// Section along the toy's side through the middle of the body's side rail at the right-hand
// clamp, seen from outside (REQ-CHAT-20261128-001): the frame's key in the rail's U, key_z_clr above
// its floor and key_y_clr from its two posts, the shoulders over the posts; the spine is cut away.
module sect_rail(on) {
    if (on) intersection() { children(); box([toy_side - 60, clamp_y - 60, -5], [clamp_x + key_x0 + key_reach / 2, clamp_y + 60, 130]); }   // through the middle of the key
    else children();
}
module clamp_key_section(state = "clamped") {
    $section = true;                                     // a colour per part (config.scad)
    color(p_body) sect_rail(true) main_body();
    color(p_frame) sect_rail(true) at_clamp() frame_at(state);
    color(p_screw) sect_rail(true) at_clamp() screw_at(state);
    color(p_foot) sect_rail(true) at_clamp() foot_at(state);
    color("#e8a39c") sect_rail(true) etch_reference(1);
}

assembly(explode, true, "all", install_lift);
