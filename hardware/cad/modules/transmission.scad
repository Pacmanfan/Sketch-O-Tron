// Sketch-O-Tron CAD — the drive: two printed herringbone gears per axis
// (involute teeth, REQ-CHAT-20261125-007). The two halves of a herringbone
// push against each other, so the knob gear is held level and at one height
// by the pinion, and there is always a tooth in contact (less play at a
// reversal). The price: a herringbone pair cannot be slid into mesh one gear
// at a time. Pinion and knob gear go on TOGETHER, meshed, and come off together.
//
//   motor pinion (z_pinion teeth, on the motor shaft)  -->  knob gear (z_knob
//   teeth, over the toy's knob).  No belt, no pulley, no idler.
//
// Motor and knob axes are parallel; their distance is not chosen but follows
// from the gears: drive_centre = module * (z_pinion + z_knob) / 2, and the
// motor is placed at that distance from the knob (config.scad). The smallest
// possible distance is set by the toy: the motor body has to stay in front of
// the toy's bottom edge (report: "motor clear of the rear wall").
//
// KNOB GEAR: one printed part.
//   teeth    above the deck, in the plane of the pinion
//   sleeve   a ring under the teeth that runs in the deck's journal bore: the
//            tooth forces go into the body, not into the toy's knob
//   socket   inside the sleeve, separate from it: slips over the knob
//            (motor_couplers.scad). It ends knob_floor_gap above the toy's
//            front face and is open at the top, so its reach does not
//            depend on the knob's height (a reference value)
// It is captive between the deck and the gear cover and comes off the knob
// with the attachment. Print: teeth down, no supports.
//
// MOTOR PINION: teeth plus a hub above them. The bore is keyed to the flat
// ground on the shaft; a hole in the side of the hub, over the flat, takes an
// M3 threaded insert for the clamping screw.
// Print: teeth down, no supports.
include <../config.scad>
use <../lib/util.scad>
use <motor_couplers.scad>

// Knob gear on the Z axis at its working height.
module knob_gear() {
    color(c_gear) {
        difference() {
            union() {
                translate([0, 0, gear_z0]) herringbone_gear(gear_module, z_knob, gear_w, gear_helix, 1, gear_pressure, gear_backlash);
                // thrust ring: the gear rides on the deck on this ring
                difference() { zcyl(journal_d + 8, deck_top + 0.15, gear_z0 + 0.01); zcyl(journal_d + 3, deck_top, gear_z0 + 1); }
                // journal sleeve
                difference() { zcyl(gear_sleeve_d, z_journal0 + 0.3, gear_z0 + 0.01); zcyl(gear_sleeve_d - 2 * journal_wall, z_journal0, gear_z0 - 0.01); }
            }
            // open at the top: the knob's height does not matter (it was a closed ceiling 2 mm above the REFERENCE knob top)
            zcyl(socket_d, gear_z0 - 1, gear_top + 1);
        }
        knob_socket(gear_z0 + 0.01);
    }
}

// The knob gear turned over for printing: tooth face on the bed, sleeve and socket rising.
module knob_gear_print() { translate([0, 0, gear_z0 + gear_top]) rotate([180, 0, 0]) knob_gear(); }

// Motor pinion on the Z axis at its working height.
module motor_pinion() {
    color(c_pinion) difference() {
        union() {
            translate([0, 0, gear_z0]) herringbone_gear(gear_module, z_pinion, gear_w, gear_helix, -1, gear_pressure, gear_backlash);
            zcyl(pinion_hub_d, gear_top - 0.01, gear_top + pinion_hub_h);
        }
        // shaft bore, with a flat when the shaft has one
        difference() {
            zcyl(motor_shaft_d + 2 * press_clr, gear_z0 - 1, gear_top + pinion_hub_h + 1);
            if (motor_shaft_flat > 0) box([motor_shaft_d / 2 - motor_shaft_flat + press_clr, -5, gear_top], [motor_shaft_d, 5, gear_top + pinion_hub_h + 2]);   // keyed in the hub only: the flat is needed on the upper part of the shaft
        }
        // hole for the M3 threaded insert, on the side of the flat: the screw bears on the flat
        translate([0, 0, gear_top + pinion_hub_h / 2]) rotate([0, 90, 0]) cylinder(d = insert_hole_d, h = pinion_hub_d);
    }
}

// Angles that put the two gears in mesh: a tooth of the pinion in a space of the knob gear.
function mesh_angle() = atan2(motor_y - knob_y, motor_x - knob_x);     // direction knob -> motor
function knob_gear_turn() = mesh_angle() + 180 / z_knob;
function pinion_turn() = mesh_angle() + 180;

// The pair of the right side in mesh (for a look at the teeth).
translate([knob_x, knob_y]) rotate(knob_gear_turn()) knob_gear();
translate([motor_x, motor_y]) rotate(pinion_turn()) motor_pinion();
