// Sketch-O-Tron CAD — test coupons: small prints that settle a fit before a
// large part is printed. Each one takes minutes.
include <../config.scad>
use <../lib/util.scad>
use <retention_system.scad>
use <motor_couplers.scad>

// Three knob rings with the bore of the knob cup at -0.15 / 0 / +0.15 mm,
// marked with 1, 2, 3 notches. Try them on the real knob.
module coupon_knob_rings() {
    for (i = [0 : 2]) translate([i * (cup_od + 6), 0, 0]) difference() {
        zcyl(cup_od, 0, 6);
        zcyl(knob_d + 2 * cup_clr + (i - 1) * 0.15, -1, 7);
        for (k = [0 : i]) rotate(k * 20) translate([cup_od / 2, 0, 3]) cube([1.6, 1.2, 8], center = true);
    }
}

// The lower part of the real knob cup (ribs or knurl included), 7 mm tall.
module coupon_knob_grip() {
    translate([0, 0, -z_cup_bottom]) intersection() { knob_cup(); zcyl(cup_od + 2, z_cup_bottom, z_cup_bottom + 7); }
}

// One clip in a piece of the bottom-edge wall: check stiffness, nose height and the snap on the toy.
module coupon_clip() {
    translate([0, -y_wall_back, -z_desk]) {
        difference() {
            union() {
                box([-clip_len / 2 - 8, y_wall_back, z_desk], [clip_len / 2 + 8, y_wall_face, z_desk + clip_h + 8]);
                box([-clip_len / 2 - 8, y_wall_back - clip_relief - 6, z_desk], [clip_len / 2 + 8, y_wall_back, floor_top]);
            }
            edge_clip_cut(0);
        }
        edge_clip_nose(0);
    }
}

// Holes and fits: M3 pilot and clearance, bearing seat, journal, motor shaft bore, drive hex.
module coupon_fits() {
    difference() {
        box([0, 0, 0], [92, 40, 6]);
        zcyl(screw_pilot_d, -1, 7, [6, 8]);  zcyl(screw_pilot_d + 0.2, -1, 7, [6, 20]);  zcyl(screw_clear_d, -1, 7, [6, 32]);
        zcyl(motor_shaft_d + 2 * press_clr, -1, 7, [16, 8]);  zcyl(motor_shaft_d + 2 * press_clr + 0.15, -1, 7, [16, 20]);
        hexprism(hex_af + 2 * fit_clr, -1, 7, [16, 32]);
        zcyl(bearing[1] + 2 * press_clr, 6 - bearing[2], 7, [42, 20]);  zcyl(bearing[1] - 3, -1, 7, [42, 20]);
        zcyl(motor_boss_d + 0.8, -1, 7, [76, 20]);
        for (x = [-1, 1], y = [-1, 1]) zcyl(screw_clear_d, -1, 7, [76 + x * motor_hole_pitch / 2, 20 + y * motor_hole_pitch / 2]);
    }
    // journal and hex to try in the bearing and in the hole above
    translate([100, 12, 0]) zcyl(bearing[0] - 2 * press_clr, 0, 8);
    translate([100, 32, 0]) hexprism(hex_af - 2 * fit_clr, 0, 8);
}

// A short piece of the knob pulley's tooth profile: check that the belt seats.
module coupon_pulley() {
    difference() {
        linear_extrude(belt_w + 1.5) gt2_pulley2d(z_knob, belt_pitch);
        zcyl(bearing[0], -1, belt_w + 3);
    }
}

coupon_fits();
