// Reference only — the purchased hardware of one clamp (never exported):
// M4 hex head bolt (the pivot axle), washer, self-locking nut, and the two
// countersunk M3 screws that hold the tower. Sizes are the assumed values in
// config.scad. Local frame of the axle, arm released (see clamp_system.scad).
include <../config.scad>
use <../lib/util.scad>

module pivot_bolt_reference() {
    color("#9aa3ad") { hexprism(pivot_head_af, z_bolt0 - pivot_head_h, z_bolt0); zcyl(pivot_d, z_bolt0 - 0.01, z_bolt1); }
}
module pivot_washer_reference() {
    color("#c8ced6") difference() { zcyl(pivot_washer[0], z_lever0 + lever_ring_t, z_lever0 + lever_ring_t + pivot_washer[1]); zcyl(pivot_d + 0.3, 0, 100); }
}
module pivot_nut_reference() {
    color("#7d8791") difference() { hexprism(pivot_nut_af, z_nut1 - pivot_nut_h, z_nut1); zcyl(pivot_d - 0.4, 0, 100); }
}
module tower_screw_reference() {
    color("#9aa3ad") { translate([0, 0, deck_top + tower_cap_t - 1.6]) cylinder(d1 = 3, d2 = screw_head_d, h = 1.6); zcyl(3, deck_top + tower_cap_t - 7.99, deck_top + tower_cap_t - 1.59); }
}

pivot_bolt_reference(); pivot_washer_reference(); pivot_nut_reference();
