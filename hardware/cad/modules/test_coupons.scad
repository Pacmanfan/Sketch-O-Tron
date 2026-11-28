// Sketch-O-Tron CAD — test coupons: small prints that settle a fit before a
// large part is printed. Each one takes minutes.
include <../config.scad>
use <../lib/util.scad>
use <motor_couplers.scad>
use <motor_mount.scad>
use <access_panels.scad>
use <cyd_enclosure.scad>
use <power_input.scad>
use <power_switch.scad>
use <clamp_system.scad>

// The knob socket alone on a small disc: try it on the real knob (press on, turn, pull off).
module coupon_knob_fit() {
    translate([0, 0, z_knob_top + 3]) rotate([180, 0, 0]) {
        knob_socket(z_knob_top + 1.01);
        difference() { zcyl(collet_od + 8, z_knob_top + 1, z_knob_top + 3); zcyl(6, z_knob_top, z_knob_top + 4); }
    }
}

// A thin pair of the two gears on a plate with pins at the computed centre distance:
// check the mesh and the backlash of this printer before printing the real gears.
// Herringbone gears: put both on their pins together, meshed.
module coupon_gear_mesh() {
    w = gear_w;      // full width: the helix has to be the real one
    box([-pitch_r(z_pinion) - 6, -8, 0], [drive_centre + 8, 8, 1.6]);
    zcyl(4.8, 0, 1.6 + w + 1);
    zcyl(4.8, 0, 1.6 + w + 1, [drive_centre, 0]);
    translate([0, tip_r(z_knob) + 14, 0]) difference() { herringbone_gear(gear_module, z_pinion, w, gear_helix, -1, gear_pressure, gear_backlash); zcyl(5.2, -1, w + 1); }
    translate([drive_centre + tip_r(z_knob) + 16, 0, 0]) difference() { herringbone_gear(gear_module, z_knob, w, gear_helix, 1, gear_pressure, gear_backlash); zcyl(5.2, -1, w + 1); }
}

// Holes and fits: M3 pilot, the hole for a board-mount insert and M3 clearance, pinion bore, knob-gear journal bore and ring, motor boss bore.
module coupon_fits() {
    difference() {
        box([0, 0, 0], [86, 44, deck_t]);
        zcyl(screw_pilot_d, -1, 7, [6, 8]);  zcyl(cyd_insert_d, -1, 7, [6, 22]);  zcyl(screw_clear_d, -1, 7, [6, 36]);
        zcyl(motor_shaft_d + 2 * press_clr, -1, 7, [16, 8]);  zcyl(motor_shaft_d + 2 * press_clr + 0.15, -1, 7, [16, 22]);
        zcyl(journal_d + 2 * journal_clr, -1, 7, [40, 22]);
        zcyl(motor_boss_d + 2 * boss_clr, -1, 7, [73, 22]);
    }
    // a ring with the journal diameter, to try in the bore
    translate([40, 70, 0]) difference() { zcyl(journal_d, 0, 6); zcyl(journal_d - 2 * journal_wall, -1, 7); }
}

// A corner of the motor pocket with its crush ribs and the deck bore: push a motor in.
module coupon_motor_pocket() {
    translate([-motor_x, -motor_y, deck_top]) rotate([180, 0, 0]) intersection() {
        box([motor_x - bay_half - wall, motor_y - bay_half - 5, deck_z - 12], [motor_x + bay_half + wall, motor_y + bay_half + rear_wall, deck_top]);
        difference() {
            union() {
                difference() {
                    box([motor_x - bay_half - wall, motor_y - bay_half - 5, deck_z - 12], [motor_x + bay_half + wall, motor_y + bay_half + rear_wall, deck_top]);
                    box([motor_x - bay_half, motor_y - bay_half - 6, -1], [motor_x + bay_half, motor_y + bay_half, deck_z]);
                }
                motor_pocket_ribs();
            }
            motor_deck_cuts();
        }
    }
}

// One snap of the gear cover with its slot: a strip of deck and a strip of cover wall.
module coupon_snap() {
    s = cover_snaps[0];
    a = s[3];
    // deck strip with the slot, printed deck top down
    translate([0, 0, deck_top]) rotate([180, 0, 0]) translate([-s[0], -s[1], 0]) intersection() {
        translate([s[0], s[1], 0]) ring_sector(s[2] - 8, s[2] + 5, a, 22, s[2], deck_z, deck_top);
        difference() { translate([s[0], s[1], 0]) ring_sector(s[2] - 8, s[2] + 5, a, 22, s[2], deck_z, deck_top); snap_slot(s); }
    }
    // cover strip with the tongue (REQ-CHAT-20261128-001), printed roof down, beside it. Its tongue fits the slot
    // in the printed body as well: try it there before printing two covers
    translate([45, 0, cover_top]) rotate([180, 0, 0]) translate([-s[0], -s[1], 0]) union() {
        difference() {
            union() {
                translate([s[0], s[1], 0]) ring_sector(s[2] - skin, s[2], a, 22, s[2], deck_top, cover_top);
                translate([s[0], s[1], 0]) ring_sector(s[2] - 8, s[2], a, 22, s[2], cover_top - skin, cover_top);
            }
            cover_tongue_window(s);
        }
        cover_tongue(s);
    }
}

// The bezel area of the deck: check the board's hole pattern, the LCD pocket and the opening.
module coupon_bezel() { translate([0, -cyd_y, deck_top]) rotate([180, 0, 0]) cyd_mount_sample(); }

module coupon_jack() { translate([-jack_x, -y_front, 0]) jack_coupon(); }
module coupon_switch() { translate([-switch_x, -y_front, 0]) switch_coupon(); }

coupon_gear_mesh();

// The clamp thread: a block with the frame's thread and a short screw, printed
// the way the real ones are (the block with its bore lying, like the frame; the
// screw standing on its head). The screw must turn in by hand over its whole
// length without binding and without rattling; if not, change thread_clr_pla /
// thread_clr_abs (or thread_clr_lying) and print it again.
module coupon_thread() {
    w = thread_d + 12;
    translate([0, 0, w / 2]) rotate([90, 0, 0]) difference() {
        translate([-w / 2, -w / 2, 0]) cube([w, w, riser_h]);
        riser_thread(0, riser_h);
    }
    translate([thread_d + 22, 0, 0]) {
        cylinder(d = 24, h = 5, $fn = 8);
        intersection() {
            clamp_thread(4.9, 5 + 20);
            union() { zcyl(thread_d + 1, 0, 5 + 20 - thread_depth); translate([0, 0, 5 + 20 - thread_depth - 0.01]) cylinder(d1 = thread_d + 0.2, d2 = thread_minor - 0.2, h = thread_depth + 0.01); }
        }
    }
}
