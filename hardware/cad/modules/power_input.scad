// Sketch-O-Tron CAD — external DC input (barrel jack), revision 2.
// The jack is in the FRONT wall, facing the user, beside the switch. No jack
// is selected: the opening is built from the placeholder values in config.scad.
include <../config.scad>
use <../lib/util.scad>

// Cut-out through the front wall (world coordinates).
module jack_cutout() {
    translate([jack_x, y_front - 1, jack_z]) rotate([-90, 0, 0]) difference() {
        cylinder(d = jack_thread_d + 0.4, h = wall + 2);
        if (jack_flat > 0) translate([-jack_thread_d, jack_thread_d / 2 - jack_flat + 0.2, -1]) cube([2 * jack_thread_d, jack_thread_d, wall + 4]);
    }
}

// Coupon: a piece of the front wall with the opening, to try the jack in.
module jack_coupon() {
    difference() {
        box([jack_x - 13, y_front, 0], [jack_x + 13, y_front + wall, jack_z + 13]);
        jack_cutout();
    }
    box([jack_x - 13, y_front, 0], [jack_x + 13, y_front + 12, 1.6]);
}

jack_coupon();
