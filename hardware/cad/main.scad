// Sketch-O-Tron V1 attachment (revision 2) — entry point.
//
// Open this file in OpenSCAD and set `part` (Customizer or the line below),
// or let build.py do it:  python3 hardware/cad/build.py all
//
// VIEWS (reference objects shown, not for export)
//   assembly, exploded, install (attachment raised above the knobs),
//   open (gear covers off), report
// PRINTABLE PARTS (in their printing orientation; reference objects never included)
//   main_body, base_plate, knob_gear, motor_pinion, gear_cover, pinion_cap
// TEST COUPONS
//   coupon_knob_fit, coupon_gear_mesh, coupon_fits, coupon_motor_pocket, coupon_snap,
//   coupon_bezel, coupon_jack, coupon_switch
include <config.scad>
use <lib/util.scad>
use <lib/report.scad>
use <assemblies/complete_assembly.scad>
use <modules/main_bridge.scad>
use <modules/transmission.scad>
use <modules/electronics_compartment.scad>
use <modules/access_panels.scad>
use <modules/test_coupons.scad>

part = "assembly";        // what to show or export (see the list above)
show_reference = true;    // views only: show toy, board, motors, jack and switch

module flipped(z) { translate([0, 0, z]) rotate([180, 0, 0]) children(); }

if (part == "assembly") assembly(explode, show_reference, "all", install_lift);
else if (part == "exploded") assembly(1, show_reference);
else if (part == "install") assembly(0, show_reference, "all", 35);
else if (part == "open") assembly(0, show_reference, "all", 0, false);
else if (part == "report") report();
// --- printable parts, each in its printing orientation --------------------
else if (part == "main_body") flipped(deck_top) main_body();
else if (part == "base_plate") base_plate();
else if (part == "knob_gear") translate([0, 0, -gear_z0]) knob_gear_print();
else if (part == "motor_pinion") translate([0, 0, -gear_z0]) motor_pinion();
else if (part == "gear_cover") flipped(cover_top) gear_cover();
else if (part == "pinion_cap") flipped(cap_top) pinion_cap();
// --- test coupons ----------------------------------------------------------
else if (part == "coupon_knob_fit") coupon_knob_fit();
else if (part == "coupon_gear_mesh") coupon_gear_mesh();
else if (part == "coupon_fits") coupon_fits();
else if (part == "coupon_motor_pocket") coupon_motor_pocket();
else if (part == "coupon_snap") coupon_snap();
else if (part == "coupon_bezel") coupon_bezel();
else if (part == "coupon_jack") coupon_jack();
else if (part == "coupon_switch") coupon_switch();
else assert(false, str("unknown part: ", part));
