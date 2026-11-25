// Sketch-O-Tron CAD — the main bridge: one printed part that is the backbone
// of the attachment.
//
//   left motor bay | centre section (electronics, console on top) | right motor bay
//
// It is a continuous box beam (floor, front wall, bottom-edge wall, four
// cross walls) across the full width, so the two motor bays are tied
// together by the bridge itself and not by the console. The bottom-edge wall
// and the cheeks locate it on the toy and carry the clips
// (retention_system.scad). The drive plates (motor_mount.scad) are screwed
// on top of the bays; the console and the shoulder covers close the centre.
//
// Print: as modelled, floor on the bed, no supports (print_guide.md).
include <../config.scad>
use <../lib/util.scad>
use <retention_system.scad>
use <cable_management.scad>
use <electronics_compartment.scad>
use <power_input.scad>

// Outline in plan view: rounded toward the user, square against the toy.
module bridge_footprint() {
    hull() {
        for (s = [-1, 1]) translate([s * (x_out - corner_r), y_front + corner_r]) circle(r = corner_r);
        translate([-x_out, y_wall_face - 1]) square([2 * x_out, 1]);
    }
}

// Corbel: a block that grows out of a wall at 45 degrees so it prints without support.
// a..b = the block; the wall is the face at Y = max.
module corbel_y(a, b) {
    h = abs(b[1] - a[1]);
    hull() {
        box(a, b);
        box([a[0], max(a[1], b[1]) - 0.1, min(a[2], b[2]) - h], [b[0], max(a[1], b[1]), max(a[2], b[2])]);
    }
}

module bridge_shell() {
    difference() {
        union() {
            // centre section up to the rim, bays up to the drive plates
            translate([0, 0, z_desk]) linear_extrude(z_rim - z_desk) bridge_footprint();
            translate([0, 0, z_desk]) linear_extrude(plate_z - z_desk) intersection() {
                bridge_footprint();
                both_sides() translate([x_bay_in, y_front - 1]) square([x_out, -y_front + 2]);
            }
            both_sides() cheek_solid();
        }
        // centre cavity and motor bays
        box([-x_bay_in, y_front + wall, floor_top], [x_bay_in, y_wall_back, z_rim + 1]);
        both_sides() box([knob_x - bay_half, y_bay_front, floor_top], [knob_x + bay_half, y_wall_back, plate_z + 1]);
    }
}

module bridge_features() {
    // console screw bosses: the screws come up from underneath through these tubes
    for (x = [-1, 1], y = [con_boss_yf, con_boss_yr]) zcyl(9, z_desk, z_rim, [x * con_boss_x, y]);
    // shoulder cover pillars
    for (x = [-1, 1], y = shoulder_y) zcyl(8, floor_top - 0.01, z_rim, [x * shoulder_x, y]);
    // ears for the lower screws of the console rear cover
    for (x = [-1, 1]) {
        corbel_y([x * ear_x - 6, y_wall_back - 6, z_rim - 4], [x * ear_x + 6, y_wall_back + 0.01, z_rim]);
        box([x * ear_x - 6, y_wall_back - 6, z_rim - 0.01], [x * ear_x + 6, y_shell_rear, z_rim + 9]);
    }
    tray_bosses();
    tie_anchors();
    both_sides() {
        // drive plate bosses at the rear of each bay (corbels on the bottom-edge wall)
        for (s = [-1, 1])
            corbel_y([knob_x + s * plate_rear[0] - 3.25, y_wall_back - 9, plate_z - 9], [knob_x + s * plate_rear[0] + 3.25, y_wall_back + 0.01, plate_z]);
        // gussets tying each bay wall into the floor of the centre section
        for (y = [y_front + wall + 14, y_wall_back - 22])
            translate([0, y, 0]) rotate([90, 0, 0]) linear_extrude(wall, center = true)
                polygon([[x_bay_in + 0.01, floor_top - 0.01], [x_bay_in - 8, floor_top - 0.01], [x_bay_in + 0.01, z_rim - 6]]);
    }
    for (x = clip_x) edge_clip_nose(x);
    both_sides() cheek_nose();
}

module bridge_holes() {
    // console screws: counterbore from below, clearance hole through the top of the boss
    for (x = [-1, 1], y = [con_boss_yf, con_boss_yr]) {
        zcyl(6.5, z_desk - 1, z_rim - 6, [x * con_boss_x, y]);
        zcyl(screw_clear_d, z_rim - 6.2, z_rim + 1, [x * con_boss_x, y]);
    }
    for (x = [-1, 1], y = shoulder_y) zcyl(screw_pilot_d, z_rim - 10, z_rim + 1, [x * shoulder_x, y]);
    for (x = [-1, 1]) translate([x * ear_x, y_wall_face + 1, ear_z]) rotate([90, 0, 0]) cylinder(d = screw_pilot_d, h = wall + 8);
    tray_boss_holes();
    both_sides() {
        // drive plate screws: front wall and rear corbels
        for (s = [-1, 1]) {
            zcyl(screw_pilot_d, plate_z - 12, plate_z + 1, [knob_x + s * plate_front[0], plate_front[1]]);
            zcyl(screw_pilot_d, plate_z - 8, plate_z + 1, [knob_x + s * plate_rear[0], plate_rear[1]]);
        }
        cable_port_cut();
        cheek_cut();
        // ventilation: floor under the motor, outer wall beside it
        vent_slots_y([knob_x - 15, motor_y - 14], [knob_x + 15, motor_y + 14], z_desk - 1, floor_top + 1, vent_w, vent_gap);
        for (y = [y_bay_front + 8 : vent_w + vent_gap : y_wall_back - 20])
            hull() for (z = [motor_z0 + 2, plate_z - 12]) translate([x_out - wall - 1, y, z]) rotate([0, 90, 0]) cylinder(d = vent_w, h = wall + 2);
    }
    // ventilation in the floor of the centre section (under the tray)
    vent_slots_y([-32, tray_y_c - 12], [32, tray_y_c + 12], z_desk - 1, floor_top + 1, vent_w, vent_gap);
    for (x = clip_x) edge_clip_cut(x);
    edge_pad_recesses();
    jack_cutout();
}

module main_bridge() {
    color(c_bridge) difference() {
        union() { bridge_shell(); bridge_features(); }
        bridge_holes();
    }
}

main_bridge();
