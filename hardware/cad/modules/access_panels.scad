// Sketch-O-Tron CAD — removable covers, revision 2.
//
//   gear_cover   low cap over one gear pair (three screws). It also keeps the
//                knob gear in the body: the gear is captive between the deck
//                and a thrust boss inside the cover. The same part fits both
//                sides when motor_angle = 0.
//   pinion_cap   small cap over the end of a motor shaft. The shaft is the
//                tallest part of the hardware; the cap covers only it, so the
//                gear cover stays low. Pressed into the cover.
//   base plate   see electronics_compartment.scad.
// Print: gear cover roof down, cap roof down; no supports.
include <../config.scad>
use <../lib/util.scad>

// Outline of the right-hand gear cover and of the deck under it, in plan view.
module cover_outline() {
    hull() {
        translate([knob_x, knob_y]) circle(r = r_cover_knob);
        translate([motor_x, motor_y]) circle(r = r_cover_pinion);
        for (p = cover_screws) translate([knob_x + p[0], knob_y + p[1]]) circle(r = 4.6);
    }
}

cap_hole_d = pinion_hub_d + 4;    // opening in the gear cover for the pinion hub and shaft

module gear_cover() {
    color(c_cover) difference() {
        union() {
            difference() {
                translate([0, 0, deck_top]) linear_extrude(cover_top - deck_top) cover_outline();
                translate([0, 0, deck_top - 1]) linear_extrude(cover_top - skin - deck_top + 1) offset(delta = -skin) cover_outline();
            }
            for (p = cover_screws) zcyl(8.5, deck_top, cover_top - 0.01, [knob_x + p[0], knob_y + p[1]]);
            // thrust boss over the middle of the knob gear
            zcyl(12, gear_top + 0.35, cover_top - 0.01, [knob_x, knob_y]);
        }
        for (p = cover_screws) {
            zcyl(screw_clear_d, deck_top - 1, cover_top + 1, [knob_x + p[0], knob_y + p[1]]);
            zcyl(6.2, deck_top + 4, cover_top + 1, [knob_x + p[0], knob_y + p[1]]);
        }
        zcyl(cap_hole_d, cover_top - skin - 1, cover_top + 1, [motor_x, motor_y]);
    }
}

// Cap over a shaft end, on the Z axis at its working height.
module pinion_cap() {
    color(c_cover) difference() {
        union() {
            zcyl(cap_hole_d + 2 * skin, cover_top, cap_top);
            zcyl(cap_hole_d - 2 * press_clr, cover_top - skin, cover_top + 0.01);     // spigot pressed into the cover
        }
        zcyl(cap_hole_d - 2.4, cover_top - skin - 1, cap_top - skin);
    }
}

gear_cover();
translate([motor_x, motor_y]) pinion_cap();
