// Sketch-O-Tron V1 attachment — entry point.
//
// Open this file in OpenSCAD and set `part` (Customizer or the line below),
// or let build.py do it:  python3 hardware/cad/build.py all
//
// VIEWS (reference objects shown, not for export)
//   assembly, exploded, drive, coupler, console, retention, electronics
// PRINTABLE PARTS (in their printing orientation; reference objects never included)
//   main_bridge, drive_plate_right, drive_plate_left, belt_cover, knob_cup,
//   knob_pulley, console_shell, console_rear_cover, shoulder_cover,
//   electronics_tray, contact_pad, contact_pad_half, stop_cap
//   optional: motor_pulley_printed; gear option: knob_gear, idler_gear, motor_pinion
// TEST COUPONS
//   coupon_knob_rings, coupon_knob_grip, coupon_clip, coupon_fits, coupon_pulley,
//   coupon_jack, coupon_switch
include <config.scad>
use <lib/util.scad>
use <lib/report.scad>
use <assemblies/complete_assembly.scad>
use <modules/main_bridge.scad>
use <modules/motor_mount.scad>
use <modules/motor_couplers.scad>
use <modules/transmission.scad>
use <modules/cyd_enclosure.scad>
use <modules/electronics_compartment.scad>
use <modules/retention_system.scad>
use <modules/access_panels.scad>
use <modules/power_input.scad>
use <modules/power_switch.scad>
use <modules/test_coupons.scad>

part = "assembly";        // what to show or export (see the list above)
show_reference = true;    // views only: show toy, board, motors and purchased parts

module flipped(z) { translate([0, 0, z]) rotate([180, 0, 0]) children(); }

if (part == "assembly") assembly(explode, show_reference);
else if (part == "exploded") assembly(1, show_reference);
else if (part == "drive" || part == "coupler" || part == "console" || part == "retention" || part == "electronics")
    assembly(explode, show_reference, part);
else if (part == "report") report();
// --- printable parts, each in its printing orientation --------------------
else if (part == "main_bridge") translate([0, 0, -z_desk]) main_bridge();
else if (part == "drive_plate_right") flipped(plate_top) drive_plate(1);
else if (part == "drive_plate_left") flipped(plate_top) drive_plate(-1);
else if (part == "belt_cover") flipped(cover_top) belt_cover();
else if (part == "knob_cup") flipped(z_cup_top) knob_cup();
else if (part == "knob_pulley") flipped(pulley_top) knob_pulley();
else if (part == "knob_gear") flipped(pulley_top) knob_gear();
else if (part == "idler_gear") translate([0, 0, -pulley_z0]) idler_gear();
else if (part == "motor_pinion") translate([0, 0, -pulley_z0 - flange_h]) motor_pinion();
else if (part == "motor_pulley_printed") translate([0, 0, -pulley_z0]) motor_pulley_printed();
else if (part == "console_shell") console_shell_print();
else if (part == "console_rear_cover") translate([0, 0, y_wall_face]) rotate([-90, 0, 0]) console_rear_cover();
else if (part == "shoulder_cover") translate([0, 0, -z_rim]) shoulder_cover();
else if (part == "electronics_tray") translate([0, 0, -floor_top - tray_lift]) electronics_tray();
else if (part == "contact_pad") contact_pad();
else if (part == "contact_pad_half") contact_pad_half();
else if (part == "stop_cap") stop_cap();
// --- test coupons ----------------------------------------------------------
else if (part == "coupon_knob_rings") coupon_knob_rings();
else if (part == "coupon_knob_grip") coupon_knob_grip();
else if (part == "coupon_clip") coupon_clip();
else if (part == "coupon_fits") coupon_fits();
else if (part == "coupon_pulley") coupon_pulley();
else if (part == "coupon_jack") jack_coupon();
else if (part == "coupon_switch") switch_coupon();
else assert(false, str("unknown part: ", part));
