// Sketch-O-Tron V1 attachment (revision 2) — entry point.
//
// Open this file in OpenSCAD and set `part` (Customizer or the line below),
// or let build.py do it:  python3 hardware/cad/build.py all
//
// VIEWS (reference objects shown, not for export)
//   assembly, exploded, install (attachment raised above the knobs),
//   open (gear covers off), report,
//   clamp_clamped, clamp_released, clamp_off, clamp_exploded, clamp_section,
//   clamp_section_released, clamp_only, clamp_print, body_underside
// PRINTABLE PARTS (in their printing orientation; reference objects never included)
//   main_body, base_plate, knob_gear, motor_pinion, gear_cover, pinion_cap,
//   clamp_frame, clamp_screw, nut_block, pressure_pad, pad_key (two of each; both sides use the same parts)
// TEST COUPONS
//   coupon_knob_fit, coupon_gear_mesh, coupon_fits, coupon_motor_pocket, coupon_snap,
//   coupon_bezel, coupon_jack, coupon_switch, coupon_thread
include <config.scad>
use <lib/util.scad>
use <lib/report.scad>
use <assemblies/complete_assembly.scad>
use <modules/main_bridge.scad>
use <modules/transmission.scad>
use <modules/electronics_compartment.scad>
use <modules/access_panels.scad>
use <modules/test_coupons.scad>
use <modules/clamp_system.scad>

part = "assembly";        // what to show or export (see the list above)
show_reference = true;    // views only: show toy, board, motors, jack and switch

module flipped(z) { translate([0, 0, z]) rotate([180, 0, 0]) children(); }

// The clamp parts in their printing orientation.
module print_clamp_frame() { translate([0, 0, frame_w / 2]) rotate([90, 0, 0]) clamp_frame(); }          // lying on one face: the layers follow the C
module print_clamp_screw() { flipped(screw_len + clamp_knob_h) clamp_screw(); }                            // standing on the knob
module print_pressure_pad() { flipped(pad_h) pressure_pad(); }                                             // contact face up
module print_pad_key() { translate([0, 0, -(pad_floor + pad_socket_h + 0.1)]) pad_key(); }                 // flat
module clamp_print_layout() {
    print_clamp_frame();
    translate([75, 60, 0]) print_clamp_screw();
    translate([75, 10, 0]) nut_block();
    translate([120, 55, 0]) print_pressure_pad();
    translate([120, 15, 0]) print_pad_key();
}

if (part == "assembly") assembly(explode, show_reference, "all", install_lift);
else if (part == "exploded") assembly(1, show_reference);
else if (part == "install") assembly(0, show_reference, "all", 35);
else if (part == "open") assembly(0, show_reference, "all", 0, false);
else if (part == "report") report();
// --- clamp views -------------------------------------------------------------
else if (part == "clamp_clamped") assembly(0, show_reference, "all", 0, true, "clamped");
else if (part == "clamp_released") assembly(0, show_reference, "all", 0, true, "released");
else if (part == "clamp_off") assembly(0, show_reference, "all", 0, true, "off");
else if (part == "clamp_only") translate([-clamp_x, -clamp_y, 0]) clamp_unit("clamped");
else if (part == "clamp_exploded") translate([-clamp_x, -clamp_y, 0]) clamp_unit("released", 1);
else if (part == "clamp_section") clamp_section("clamped");
else if (part == "clamp_section_released") clamp_section("released");
else if (part == "clamp_print") clamp_print_layout();
else if (part == "body_underside") main_body();
// --- printable parts, each in its printing orientation --------------------
else if (part == "main_body") flipped(deck_top) main_body();
else if (part == "base_plate") base_plate();
else if (part == "knob_gear") translate([0, 0, -gear_z0]) knob_gear_print();
else if (part == "motor_pinion") translate([0, 0, -gear_z0]) motor_pinion();
else if (part == "gear_cover") flipped(cover_top) gear_cover();
else if (part == "pinion_cap") flipped(cap_top) pinion_cap();
else if (part == "clamp_frame") print_clamp_frame();
else if (part == "clamp_screw") print_clamp_screw();
else if (part == "nut_block") nut_block();
else if (part == "pressure_pad") print_pressure_pad();
else if (part == "pad_key") print_pad_key();
// --- test coupons ----------------------------------------------------------
else if (part == "coupon_knob_fit") coupon_knob_fit();
else if (part == "coupon_gear_mesh") coupon_gear_mesh();
else if (part == "coupon_fits") coupon_fits();
else if (part == "coupon_motor_pocket") coupon_motor_pocket();
else if (part == "coupon_snap") coupon_snap();
else if (part == "coupon_bezel") coupon_bezel();
else if (part == "coupon_jack") coupon_jack();
else if (part == "coupon_switch") coupon_switch();
else if (part == "coupon_thread") coupon_thread();
else assert(false, str("unknown part: ", part));
