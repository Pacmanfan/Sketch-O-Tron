// Sketch-O-Tron CAD — on/off switch opening, revision 2.
// A push-on/push-off switch with a round body: a 12.5 mm hole in the FRONT
// wall, facing the user, beside the barrel jack, and 25 mm of clearance
// behind the panel (both given by the owner). The size of its nut or collar
// on the panel is still a placeholder (switch_nut_d).
include <../config.scad>
use <../lib/util.scad>

// Cut-out through the front wall (world coordinates).
module switch_cutout() {
    translate([switch_x, y_front - 1, switch_z]) rotate([-90, 0, 0]) cylinder(d = switch_hole_d + 0.3, h = wall + 2);
}

// Coupon: a piece of the front wall with the hole, to try the switch in.
module switch_coupon() {
    difference() {
        box([switch_x - 13, y_front, 0], [switch_x + 13, y_front + wall, switch_z + 13]);
        switch_cutout();
    }
    box([switch_x - 13, y_front, 0], [switch_x + 13, y_front + 12, 1.6]);
}

switch_coupon();
