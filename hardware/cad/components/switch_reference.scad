// Reference only — the push-on/push-off switch: round body, 12.5 mm mounting
// hole, 25 mm behind the panel (owner's figures); the collar and button are
// placeholders. NEVER part of a printable export.
// Origin: centre of the hole on the outer panel surface; +Z points out of the panel.
include <../config.scad>

module switch_reference() {
    color("#151515") translate([0, 0, -switch_body_depth]) cylinder(d = switch_hole_d - 0.3, h = switch_body_depth);
    color("#9a9a9a") cylinder(d = switch_nut_d, h = 2);
    color("#c22") translate([0, 0, 2]) cylinder(d = switch_hole_d - 4, h = 3);
}

switch_reference();
