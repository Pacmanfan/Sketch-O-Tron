// Sketch-O-Tron CAD — transmission parts.
//
// The motor axis is parallel to the knob axis and drive_centre away from it
// (the motor sits below the knob, toward the user). Two interchangeable
// options are modelled (config.scad, transmission):
//
//   "belt"  GT2 belt, purchased or printed pulley on the motor, printed
//           pulley on the knob spindle. Lowest backlash, tension set with the
//           motor slots. DEFAULT.
//   "gear"  printed spur gears: pinion, idler on an M5 axle, knob gear.
//           No purchased belt, but two meshes of backlash.
//
// Direct drive and a right-angle (bevel) drive were evaluated and not
// modelled: documentation/design_notes.md.
//
// All parts here are built on the Z axis at their working height (world Z)
// and moved to the knob or motor axis by the assembly.
include <../config.scad>
use <../lib/util.scad>

journal_d = bearing[0] - 2 * press_clr;    // light press fit in the bearing's inner ring

// Journal, shoulder, drive hex and retaining-screw bore shared by the belt and the gear version.
module spindle_body() {
    zcyl(journal_d, plate_z - journal_below, pulley_z0 + 0.01);                  // through the bearing
    zcyl(bearing[0] + 3, plate_top, pulley_z0 + 0.01);                           // shoulder on the inner ring
    hexprism(hex_af - 2 * fit_clr, z_hex_end, plate_z - journal_below + 0.01);   // drives the knob cup
}

// Knob pulley (belt option). Print upside down: top flange on the bed.
module knob_pulley() {
    od = pd_knob - 0.76;
    color(c_drive) difference() {
        union() {
            spindle_body();
            translate([0, 0, pulley_z0]) cylinder(d1 = od + 2.4, d2 = od, h = flange_h);
            translate([0, 0, pulley_z0 + flange_h - 0.01]) linear_extrude(drive_w + 0.02) gt2_pulley2d(z_knob, belt_pitch);
            translate([0, 0, pulley_z0 + flange_h + drive_w]) cylinder(d1 = od, d2 = od + 2.4, h = flange_h);
        }
        zcyl(screw_clear_d, z_hex_end - 1, pulley_top + 1);
    }
}

// Knob gear (gear option), same spindle.
module knob_gear() {
    color(c_drive) difference() {
        union() {
            spindle_body();
            zcyl(bearing[0] + 6, pulley_z0, pulley_z0 + flange_h + 0.01);
            translate([0, 0, pulley_z0 + flange_h]) linear_extrude(drive_w) gear2d(gear_module, gear_z_knob);
        }
        zcyl(screw_clear_d, z_hex_end - 1, pulley_top + 1);
    }
}

// Hub that clamps on the motor shaft: a radial self-tapping M3 screw bears on the shaft.
// (Whether the shafts have a flat is not known; a flat makes this far more secure.)
module shaft_hub(z0, h, d = 16) {
    difference() {
        zcyl(d, z0, z0 + h);
        translate([0, 0, z0 + h / 2]) rotate([0, 90, 0]) cylinder(d = screw_pilot_d, h = d);
    }
}

// Printed motor pulley (belt option). A purchased aluminium 20-tooth pulley is the better choice.
module motor_pulley_printed() {
    od = pd_motor - 0.76;
    z0 = pulley_z0;
    color(c_drive) difference() {
        union() {
            translate([0, 0, z0]) cylinder(d1 = od + 3, d2 = od, h = flange_h);
            translate([0, 0, z0 + flange_h - 0.01]) linear_extrude(drive_w + 0.02) gt2_pulley2d(z_motor, belt_pitch);
            translate([0, 0, z0 + flange_h + drive_w]) cylinder(d1 = od, d2 = od + 3, h = flange_h);
            shaft_hub(z0 + pulley_h - 0.01, 7);
        }
        zcyl(motor_shaft_d + 2 * press_clr, z0 - 1, z0 + pulley_h + 8);
    }
}

// Motor pinion (gear option).
module motor_pinion() {
    z0 = pulley_z0 + flange_h;
    color(c_drive) difference() {
        union() {
            translate([0, 0, z0]) linear_extrude(drive_w) gear2d(gear_module, gear_z_motor);
            shaft_hub(z0 + drive_w - 0.01, 7, 14);
        }
        zcyl(motor_shaft_d + 2 * press_clr, z0 - 1, z0 + drive_w + 8);
    }
}

// Idler (gear option): runs on an M5 screw through the drive plate.
module idler_gear() {
    z0 = pulley_z0 + flange_h;
    color(c_drive) difference() {
        union() {
            translate([0, 0, z0]) linear_extrude(drive_w) gear2d(gear_module, gear_z_idler);
            zcyl(10, pulley_z0, z0 + 0.01);
        }
        zcyl(5.25, pulley_z0 - 1, z0 + drive_w + 1);
    }
}

if (transmission == "gear") knob_gear(); else knob_pulley();
