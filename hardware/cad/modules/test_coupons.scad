// Sketch-O-Tron CAD — test coupons: small prints that settle a fit before a
// large part is printed. Each one takes minutes.
include <../config.scad>
use <../lib/util.scad>
use <motor_couplers.scad>
use <motor_mount.scad>
use <cyd_enclosure.scad>
use <power_input.scad>
use <power_switch.scad>

// The knob socket alone on a small disc: try it on the real knob (press on, turn, pull off).
module coupon_knob_fit() {
    translate([0, 0, z_knob_top + 3]) rotate([180, 0, 0]) {
        knob_socket(z_knob_top + 1.01);
        difference() { zcyl(collet_od + 8, z_knob_top + 1, z_knob_top + 3); zcyl(6, z_knob_top, z_knob_top + 4); }
    }
}

// A thin pair of the two gears on a plate with pins at the computed centre distance:
// check the mesh and the backlash of this printer before printing the real gears.
module coupon_gear_mesh() {
    w = 3;
    box([-pitch_r(z_pinion) - 6, -8, 0], [drive_centre + 8, 8, 1.6]);
    zcyl(4.8, 0, 1.6 + w + 1);
    zcyl(4.8, 0, 1.6 + w + 1, [drive_centre, 0]);
    translate([0, tip_r(z_knob) + 14, 0]) linear_extrude(w) difference() { gear2d(gear_module, z_pinion, gear_pressure, gear_backlash); circle(d = 5.2); }
    translate([drive_centre + tip_r(z_knob) + 16, 0, 0]) linear_extrude(w) difference() { gear2d(gear_module, z_knob, gear_pressure, gear_backlash); circle(d = 5.2); }
}

// Holes and fits: M3 pilot and clearance, motor shaft bore, knob-gear journal, motor boss and hole pattern with its counterbored slots.
module coupon_fits() {
    difference() {
        union() {
            box([0, 0, 0], [58, 44, deck_t]);
            translate([-motor_x + 80, -motor_y + 22, -deck_z]) intersection() {
                box([motor_x - 26, motor_y - 22, deck_z], [motor_x + 26, motor_y + 22, deck_top]);
                difference() { box([motor_x - 26, motor_y - 22, deck_z], [motor_x + 26, motor_y + 22, deck_top]); motor_deck_cuts(); }
            }
        }
        zcyl(screw_pilot_d, -1, 7, [6, 8]);  zcyl(screw_pilot_d + 0.2, -1, 7, [6, 22]);  zcyl(screw_clear_d, -1, 7, [6, 36]);
        zcyl(motor_shaft_d + 2 * press_clr, -1, 7, [16, 8]);  zcyl(motor_shaft_d + 2 * press_clr + 0.15, -1, 7, [16, 22]);
        zcyl(journal_d + 2 * fit_clr, -1, 7, [38, 22]);
    }
    // a ring with the journal diameter, to try in the bore
    translate([38, 70, 0]) difference() { zcyl(journal_d, 0, 6); zcyl(journal_d - 2 * journal_wall, -1, 7); }
}

// The bezel area of the deck: check the board's hole pattern, the LCD pocket and the opening.
module coupon_bezel() { translate([0, -cyd_y, deck_top]) rotate([180, 0, 0]) cyd_mount_sample(); }

module coupon_jack() { translate([-jack_x, -y_front, 0]) jack_coupon(); }
module coupon_switch() { translate([-switch_x, -y_front, 0]) switch_coupon(); }

coupon_gear_mesh();
