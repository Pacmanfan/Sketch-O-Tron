// Sketch-O-Tron CAD — electronics compartment (the centre section of the
// bridge, under and behind the console).
//
// No driver, regulator or expansion board is selected, so nothing here is
// shaped for a particular board. The compartment offers a removable TRAY with
// a grid of self-tapping holes: any board can be screwed or tied to it, the
// tray can be drilled or reprinted for the final parts, and the power wiring
// passes underneath it. Motor drivers may equally be tied to the tray's ends
// next to their motors.
include <../config.scad>
use <../lib/util.scad>

// Free volume above the tray (reported by lib/report.scad).
function compartment_volume() = [2 * console_half_w, y_wall_back - (y_front + wall), z_rim - (floor_top + tray_lift + tray_t)];

// The tray in its assembled position.
module electronics_tray() {
    z0 = floor_top + tray_lift;
    color(c_tray) difference() {
        rbox([-tray_size[0] / 2, tray_y_c - tray_size[1] / 2, z0], [tray_size[0] / 2, tray_y_c + tray_size[1] / 2, z0 + tray_t], 3);
        // fixing holes
        for (x = [-1, 1], y = [-1, 1]) zcyl(screw_clear_d, z0 - 1, z0 + tray_t + 1, [x * tray_boss[0], tray_y_c + y * tray_boss[1]]);
        // grid of pilot holes for boards, stand-offs and cable ties
        nx = floor((tray_size[0] - 24) / tray_pitch / 2);
        ny = floor((tray_size[1] - 12) / tray_pitch / 2);
        for (i = [-nx : nx], j = [-ny : ny])
            if (!(abs(i) == nx && abs(j) == ny)) zcyl(screw_pilot_d, z0 - 1, z0 + tray_t + 1, [i * tray_pitch, tray_y_c + j * tray_pitch]);
    }
}

// Bosses for the tray on the bridge floor (added to the bridge).
module tray_bosses() {
    for (x = [-1, 1], y = [-1, 1]) zcyl(8, floor_top - 0.01, floor_top + tray_lift, [x * tray_boss[0], tray_y_c + y * tray_boss[1]]);
}
module tray_boss_holes() {
    for (x = [-1, 1], y = [-1, 1]) zcyl(screw_pilot_d, floor_top + 0.8, floor_top + tray_lift + 1, [x * tray_boss[0], tray_y_c + y * tray_boss[1]]);
}

electronics_tray();
