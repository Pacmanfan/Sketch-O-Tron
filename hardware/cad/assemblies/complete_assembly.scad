// Sketch-O-Tron CAD — the complete assembly.
//
// assembly(e, ref, what): e = 0 assembled .. 1 exploded; ref = show the
// reference objects (toy, board, motors, purchased parts — never exported);
// what = "all" or one subsystem: "drive", "coupler", "console", "retention",
// "electronics".
include <../config.scad>
use <../lib/util.scad>
use <../modules/main_bridge.scad>
use <../modules/motor_mount.scad>
use <../modules/motor_couplers.scad>
use <../modules/transmission.scad>
use <../modules/cyd_enclosure.scad>
use <../modules/electronics_compartment.scad>
use <../modules/retention_system.scad>
use <../modules/access_panels.scad>
use <../components/etch_reference.scad>
use <../components/cyd_reference.scad>
use <../components/motor_reference.scad>
use <../components/barrel_jack_reference.scad>
use <../components/switch_reference.scad>

module drive_side(s, e, ref, coupler_only = false, cover = true) {
    m = motor_xy(s);
    mx = s * m[0];
    if (!coupler_only) {
        translate([0, 0, e * 45]) drive_plate(s);
        translate([0, 0, e * 45]) for (p = stop_posts) if (use_pads) translate([s * (knob_x + p[0]), knob_y + p[1], z_stop - pad_t - e * 12]) stop_cap();
        if (cover) translate([0, 0, e * 120]) mirror([s > 0 ? 0 : 1, 0, 0]) belt_cover();
    }
    translate([s * knob_x, knob_y, e * 85]) if (transmission == "gear") knob_gear(); else knob_pulley();
    translate([s * knob_x, knob_y, e * 20]) knob_cup();
    if (transmission == "gear" && !coupler_only) {
        i = idler_xy(s);
        translate([s * i[0], i[1], e * 85]) idler_gear();
        translate([mx, m[1], e * 85]) motor_pinion();
    }
    if (ref && !coupler_only) {
        translate([mx, m[1], plate_z + e * 12]) motor_reference();
        translate([s * knob_x, knob_y, plate_top - bearing[2] + e * 65]) bearing_reference();
        if (transmission == "belt") {
            translate([mx, m[1], belt_z - 1 - (belt_w + 1.5) / 2 + e * 85]) motor_pulley_reference();
            translate([0, 0, e * 85]) belt_reference([mx, m[1]], pd_motor, [s * knob_x, knob_y], pd_knob, belt_z, belt_w);
        }
    }
}

module console_group(e, ref) {
    translate([0, 0, e * 70]) {
        console_shell();
        if (ref) {
            translate([0, e * 14 * cos(display_tilt), -e * 14 * sin(display_tilt)])
                face_frame() translate([0, face_c, pcb_n]) rotate(cyd_flip ? 180 : 0) cyd_reference();
            translate([switch_x, switch_y, console_top + e * 15]) switch_reference();
        }
        translate([0, e * 30, 0]) console_rear_cover();
    }
}

module assembly(e = 0, ref = true, what = "all") {
    all = what == "all";
    if (ref && what != "drive" && what != "console") etch_reference();
    if (ref && (what == "drive" || what == "coupler")) for (s = [-1, 1]) color("#f4f4f4") zcyl(knob_d, z_face, z_knob_top, [s * knob_x, knob_y]);
    if (all || what == "retention" || what == "electronics") {
        main_bridge();
        if (use_pads) translate([0, e * 12, 0]) pads_assembled();
    }
    if (all || what == "electronics") {
        translate([0, 0, e * 25]) electronics_tray();
        if (ref) translate([jack_side * (x_out + e * 25), jack_y, jack_z]) mirror([jack_side > 0 ? 0 : 1, 0, 0]) barrel_jack_reference();
    }
    if (all) both_sides() translate([0, 0, e * 40]) shoulder_cover();
    if (all || what == "drive") for (s = [-1, 1]) drive_side(s, e, ref, false, all);   // the drive view leaves the belt covers off
    if (what == "coupler") for (s = [-1, 1]) drive_side(s, e, ref, true);
    if (all || what == "console") console_group(e, ref);
}

assembly(explode);
