// Sketch-O-Tron CAD — knob coupler: the KNOB CUP.
//
// A cup that drops over the toy's knob. It is a separate, replaceable part:
//   * It is driven by the hex on the knob spindle and FLOATS on it: it rests
//     on the knob under its own weight, so the engagement depth adjusts
//     itself (float_up / float_down) and no axial force goes into the toy.
//   * It grips the knob without adhesive. knob_profile selects how:
//       "ribs"    crush ribs on a round bore (default; works without knowing the knurl)
//       "round"   plain bore (fit set by cup_clr; add a rubber band or O-ring in the bore)
//       "knurled" ridges matching the knob's flutes (needs the measured flute count and depth)
//   * A long M3 screw through the spindle threads into the cup's ceiling and
//     only keeps the cup from falling off when the attachment is lifted.
// The knob geometry is a reference value, not a measurement: print the knob
// ring coupon (test_coupons.scad) on the real knob first.
//
// Print: hub down (hex opening on the bed), no supports.
include <../config.scad>
use <../lib/util.scad>

bore_d = knob_d + 2 * cup_clr;

// The cup on the Z axis at its nominal working height (world Z).
module knob_cup() {
    color(c_coupler) difference() {
        union() {
            zcyl(cup_od, z_cup_bottom, z_hex_floor);
            // cone up to the hub: at least 45 degrees so it prints hub-down without support
            hull() {
                zcyl(cup_od, z_hex_floor - 0.01, z_hex_floor);
                zcyl(cup_hub_d, z_hex_floor + max((cup_od - cup_hub_d) / 2, 0.1) - 0.01, z_hex_floor + max((cup_od - cup_hub_d) / 2, 0.1));
            }
            zcyl(cup_hub_d, z_hex_floor, z_cup_top);
        }
        // knob socket with a lead-in
        zcyl(bore_d, z_cup_bottom - 1, z_cup_ceil);
        translate([0, 0, z_cup_bottom - 0.01]) cylinder(d1 = bore_d + 2, d2 = bore_d, h = 1);
        // hex pocket and the pilot for the retaining screw
        hexprism(hex_af + 2 * fit_clr, z_hex_floor, z_cup_top + 1);
        zcyl(screw_pilot_d, z_cup_ceil - 1, z_hex_floor + 1);
    }
    // grip features in the bore
    color(c_coupler) intersection() {
        zcyl(bore_d + 0.2, z_cup_bottom + 1.2, z_cup_ceil + 0.01);
        union() {
            if (knob_profile == "ribs")
                for (i = [0 : cup_rib_n - 1]) rotate(i * 360 / cup_rib_n)
                    zcyl(1.6, z_cup_bottom + 1.2, z_cup_ceil + 0.01, [bore_d / 2 + 0.8 - cup_rib_h, 0]);
            if (knob_profile == "knurled")
                for (i = [0 : knob_flutes - 1]) rotate(i * 360 / knob_flutes)
                    translate([bore_d / 2 - knob_flute_depth, 0, z_cup_bottom + 1.2]) rotate(45)
                        cube([PI * knob_d / knob_flutes / 2, PI * knob_d / knob_flutes / 2, z_cup_ceil - z_cup_bottom - 1.19]);
        }
    }
}

knob_cup();
