// Reference only — the DC barrel jack: 11 mm mounting hole, 25 mm behind the
// panel (owner's figures); nut and flange are placeholders. NEVER exported.
// Origin: on the outer panel surface, axis along +X pointing OUT of the panel.
include <../config.scad>

module barrel_jack_reference(panel_t = wall) {
    color("#222") rotate([0, 90, 0]) {
        translate([0, 0, -panel_t - jack_body_len]) cylinder(d = jack_thread_d, h = jack_body_len + panel_t);
        cylinder(d = jack_thread_d + 3, h = 1.5);
    }
    color("#999") rotate([0, 90, 0]) translate([0, 0, -panel_t - 2.5]) cylinder(d = jack_nut_af / cos(30), h = 2.5, $fn = 6);
}

barrel_jack_reference();
