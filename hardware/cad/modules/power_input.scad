// Sketch-O-Tron CAD — external DC input (barrel jack). No jack is selected:
// the opening is built from the placeholder values in config.scad.
//
// Position: the outer END wall of one motor housing, in the space behind the
// motor and below it, with the cable leaving sideways along the desk. The
// rear of the console (the spec's first preference) faces the toy: a plug
// there would lie across the toy's front face toward the drawing screen
// (documentation/design_notes.md).
include <../config.scad>
use <../lib/util.scad>

// Cut-out through the end wall (world coordinates).
module jack_cutout() {
    translate([jack_side * (x_out - wall - 1), jack_y, jack_z]) rotate([0, 90, 0]) translate([0, 0, jack_side > 0 ? 0 : -wall - 2])
        difference() {
            cylinder(d = jack_thread_d + 0.4, h = wall + 2);
            // optional anti-rotation flat
            if (jack_flat > 0) translate([-jack_thread_d, jack_thread_d / 2 - jack_flat + 0.2, -1]) cube([2 * jack_thread_d, jack_thread_d, wall + 4]);
        }
}

// Stand-alone sample of the wall with the opening (a coupon to try the jack in).
module jack_coupon() {
    difference() {
        box([x_out - wall, jack_y - 14, floor_top - floor_t], [x_out, jack_y + 14, jack_z + 14]);
        translate([x_out - wall - 1, jack_y, jack_z]) rotate([0, 90, 0]) cylinder(d = jack_thread_d + 0.4, h = wall + 2);
    }
    box([x_out - 14, jack_y - 14, floor_top - floor_t], [x_out, jack_y + 14, floor_top]);
}

jack_coupon();
