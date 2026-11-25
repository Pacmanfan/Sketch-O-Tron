// Sketch-O-Tron CAD — interference test between two solids of the assembly.
// build.py renders intersection(a, b) for every pair it lists; an empty
// result means the two do not collide.
include <../config.scad>
use <util.scad>
use <../modules/main_bridge.scad>
use <../modules/motor_mount.scad>
use <../modules/motor_couplers.scad>
use <../modules/transmission.scad>
use <../modules/cyd_enclosure.scad>
use <../modules/electronics_compartment.scad>
use <../modules/access_panels.scad>
use <../components/etch_reference.scad>
use <../components/cyd_reference.scad>
use <../components/motor_reference.scad>
use <../components/barrel_jack_reference.scad>
use <../components/switch_reference.scad>

a = "bridge";
b = "plate";

module solid(n) {
    m = motor_xy(1);
    if (n == "bridge") main_bridge();
    else if (n == "plate") drive_plate(1);
    else if (n == "plate_left") drive_plate(-1);
    else if (n == "belt_cover") belt_cover();
    else if (n == "knob_pulley") translate([knob_x, knob_y, 0]) { if (transmission == "gear") knob_gear(); else knob_pulley(); }
    else if (n == "knob_cup") translate([knob_x, knob_y, 0]) knob_cup();
    else if (n == "knob_cup_up") translate([knob_x, knob_y, float_up]) knob_cup();
    else if (n == "console") console_shell();
    else if (n == "rear_cover") console_rear_cover();
    else if (n == "shoulder") shoulder_cover();
    else if (n == "tray") electronics_tray();
    else if (n == "toy") etch_reference(1);
    else if (n == "motor") translate([m[0], m[1], plate_z]) motor_reference();
    else if (n == "motor_rear") translate([m[0], m[1] + motor_adjust, plate_z]) motor_reference();
    else if (n == "motor_front") translate([m[0], m[1] - motor_adjust, plate_z]) motor_reference();
    else if (n == "motor_pulley") translate([m[0], m[1], belt_z - 1 - (belt_w + 1.5) / 2]) motor_pulley_reference();
    else if (n == "belt") belt_reference(m, pd_motor, [knob_x, knob_y], pd_knob, belt_z, belt_w);
    else if (n == "bearing") translate([knob_x, knob_y, plate_top - bearing[2]]) bearing_reference();
    else if (n == "cyd") face_frame() translate([0, face_c, pcb_n]) rotate(cyd_flip ? 180 : 0) cyd_reference();
    else if (n == "switch") translate([switch_x, switch_y, console_top]) switch_reference();
    else if (n == "jack") translate([jack_side * x_out, jack_y, jack_z]) mirror([jack_side > 0 ? 0 : 1, 0, 0]) barrel_jack_reference();
    else assert(false, str("unknown solid ", n));
}

intersection() { solid(a); solid(b); }
