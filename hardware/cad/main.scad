// Sketch-O-Tron V1 attachment (revision 2) — entry point.
//
// Open this file in OpenSCAD and set `part` (Customizer or the line below),
// or let build.py do it:  python3 hardware/cad/build.py all
//
// VIEWS (reference objects shown, not for export)
//   assembly, exploded, install (attachment raised above the knobs),
//   open (gear covers off), report,
//   clamp_clamped, clamp_released, clamp_off, clamp_exploded, clamp_section,
//   clamp_section_released, clamp_key, clamp_key_released, clamp_only, clamp_print, body_underside,
//   parts_layout, exploded_front, exploded_back, exploded_left, exploded_right, exploded_top, exploded_below
// PRINTABLE PARTS (in their printing orientation; reference objects never included)
//   main_body, base_plate, knob_gear, motor_pinion, gear_cover, pinion_cap,
//   clamp_frame, clamp_screw, pressure_foot (two of each; both sides use the same parts),
//   name_label_<key> (one; a lettering option of label_options in config.scad, REQ-CHAT-20261201-001)
// LABEL VIEWS
//   label_options (every lettering option, as printed, side by side)
// TEST COUPONS
//   coupon_knob_fit, coupon_gear_mesh, coupon_fits, coupon_motor_pocket, coupon_snap,
//   coupon_bezel, coupon_jack, coupon_switch, coupon_thread
include <config.scad>
use <lib/util.scad>
use <lib/report.scad>
use <assemblies/complete_assembly.scad>
use <modules/main_bridge.scad>
use <modules/main_body_r3.scad>
use <modules/transmission.scad>
use <modules/electronics_compartment.scad>
use <modules/access_panels.scad>
use <modules/test_coupons.scad>
use <modules/clamp_system.scad>
use <modules/name_label.scad>

part = "assembly";        // what to show or export (see the list above)
show_reference = true;    // views only: show toy, board, motors, jack and switch

// "name_label_<key>" -> key, or undef for any other part name
function label_key(p) = let(k = [for (o = label_options) if (str("name_label_", o[0]) == p) o[0]]) len(k) ? k[0] : undef;

// Every lettering option as printed, one above the other, the first at the top (REQ-CHAT-20261201-001).
module label_options_layout() {
    for (i = [0 : len(label_options) - 1]) translate([0, -i * 34, 0]) name_label(label_options[i][0]);
}

module flipped(z) { translate([0, 0, z]) rotate([180, 0, 0]) children(); }

// The clamp parts in their printing orientation.
module print_clamp_frame() { translate([0, 0, -frame_y0]) rotate([90, 0, 0]) clamp_frame(); }          // lying on one face: the layers follow the C
module print_clamp_screw() { flipped(screw_len + clamp_knob_h) clamp_screw(); }                            // standing on the knob
module clamp_print_layout() {
    print_clamp_frame();
    translate([70, 50, 0]) print_clamp_screw();
    translate([110, 30, 0]) pressure_foot();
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
else if (part == "clamp_key") clamp_key_section("clamped");
else if (part == "clamp_key_released") clamp_key_section("released");
else if (part == "clamp_print") clamp_print_layout();
else if (part == "body_underside") main_body();
// --- main body revision 3: concept (REQ-CHAT-20261203-013) ------------------
else if (part == "r3_assembly") { $body_rev = 3; assembly(0, show_reference); }
else if (part == "r3_exploded") { $body_rev = 3; assembly(1, show_reference); }
else if (part == "r3_body") main_body_r3();
else if (part == "r3_body_underside") main_body_r3();
// --- printable parts, each in its printing orientation --------------------
else if (part == "main_body") flipped(deck_top) main_body();
else if (part == "base_plate") base_plate();
else if (part == "knob_gear") translate([0, 0, -gear_z0]) knob_gear_print();
else if (part == "motor_pinion") translate([0, 0, -gear_z0]) motor_pinion();
else if (part == "gear_cover") translate([0, 0, -cover_tip_z]) gear_cover();     // upright on its legs (REQ-CHAT-20261130-001)
else if (part == "pinion_cap") translate([0, 0, -(cover_top - cap_spigot_len)]) pinion_cap();     // standing on its spigot's end (REQ-CHAT-20261129-003/-004: round top, spigot restored)
else if (part == "clamp_frame") print_clamp_frame();
else if (part == "clamp_screw") print_clamp_screw();
else if (part == "pressure_foot") pressure_foot();
else if (label_key(part) != undef) name_label(label_key(part));     // backing on the bed; change filament at label_back_t
else if (part == "label_options") label_options_layout();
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
