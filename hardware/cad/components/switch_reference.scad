// Reference only — a snap-in rocker switch (placeholder dimensions; no
// switch is selected). NEVER part of a printable export.
// Origin: centre of the cut-out on the outer panel surface, body toward -Z.
include <../config.scad>
use <../lib/util.scad>

module switch_reference() {
    color("#151515") {
        box([-switch_bezel_l / 2, -switch_bezel_w / 2, 0], [switch_bezel_l / 2, switch_bezel_w / 2, 2]);
        box([-switch_cut_l / 2 + 0.2, -switch_cut_w / 2 + 0.2, -switch_body_depth], [switch_cut_l / 2 - 0.2, switch_cut_w / 2 - 0.2, 0]);
    }
    color("#c22") translate([0, 0, 2]) rotate([0, 8, 0]) box([-7, -5, 0], [7, 5, 1.5]);
}

switch_reference();
