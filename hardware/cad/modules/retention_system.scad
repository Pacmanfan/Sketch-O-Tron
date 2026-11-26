// Sketch-O-Tron CAD — putting the attachment on the toy.
//
// The attachment is lowered straight down with both clamps taken off: the two
// knob gears, captive in the body, slip over the toy's knobs and locate it;
// the side guides pass down the toy's sides and the front shoes come to rest
// on the toy's front frame. The two clamps then fasten it to the housing
// (clamp_system.scad). The knob gears only locate and turn the knobs.
//
// This file only provides the arrows of the installation view.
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
