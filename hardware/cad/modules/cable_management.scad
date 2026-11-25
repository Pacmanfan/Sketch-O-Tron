// Sketch-O-Tron CAD — cable routing features of the bridge.
//
// Routes (documentation/assembly.md has the picture):
//   * the "rear trunk": the space along the bottom-edge wall behind the
//     motors carries the DC input from the jack and the motor leads to the
//     centre section through a cable port in each bay wall;
//   * power wiring stays on the floor under the electronics tray, the CYD
//     and its signal wiring are above the tray;
//   * tie anchors hold the bundles away from the motor bodies and the clips.
include <../config.scad>
use <../lib/util.scad>

// A bridge-shaped anchor for a cable tie, standing on the floor. Long axis along X.
module tie_anchor() {
    difference() {
        box([-6, -2.5, 0], [6, 2.5, 5]);
        box([-3.5, -3, -0.1], [3.5, 3, 2.6]);      // 7 x 2.6 opening: a short printable bridge
    }
}

// Positions of the tie anchors on the floor: [x, y, rotation].
function tie_anchor_positions() = [
    [0, y_wall_back - clip_relief - 5, 0],
    [-shoulder_x, tray_y_c, 90], [shoulder_x, tray_y_c, 90],
    [-knob_x + 8, y_wall_back - 12, 0], [knob_x - 8, y_wall_back - 12, 0]];

module tie_anchors() {
    for (p = tie_anchor_positions()) translate([p[0], p[1], floor_top - 0.01]) rotate(p[2]) tie_anchor();
}

// Opening in a bay wall toward the centre section (right side; mirror for the left).
module cable_port_cut() {
    box([x_bay_in - 0.1, y_wall_back - 2 - cable_port[0], floor_top], [x_bay_in + wall + 0.1, y_wall_back - 2, floor_top + cable_port[1]]);
}

tie_anchor();
