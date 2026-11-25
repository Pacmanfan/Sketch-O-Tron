// Sketch-O-Tron CAD — mounting on the toy (revision 2: press-down).
//
// There is NO retention mechanism. The attachment is lowered straight down:
// the two knob gears, which are captive in the body, slip over the toy's two
// knobs and are the only locating interface (X, Y and rotation). Vertically
// the body simply stands on the table, in the same plane as the toy's back
// and the motors' bottoms. Nothing grips, wraps or hooks the toy's housing;
// the body keeps toy_gap away from the toy's bottom edge and the deck stays
// above its front face. Lifting the attachment pulls the gears off the knobs.
//
// What holds it in place in use: its weight (two motors) on the table and the
// friction of the knob sockets (transmission.scad, knob_fit). Gear forces are
// taken by the body's journals, not by the knobs.
//
// This file only provides the installation visualisation.
include <../config.scad>
use <../lib/util.scad>

// Arrows showing the installation direction above the two knobs (reference only).
module install_arrows(lift) {
    if (lift > 0) color("#e03131") for (s = [-1, 1]) translate([s * knob_x, knob_y, cap_top + lift + 6]) {
        zcyl(3, 8, 8 + min(lift, 30));
        cylinder(d1 = 0.5, d2 = 9, h = 8);
    }
}

install_arrows(30);
