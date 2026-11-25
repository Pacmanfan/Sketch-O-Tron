// Sketch-O-Tron CAD — electronics space and its BASE PLATE, revision 2.
//
// The electronics live in the centre section, under the flat CYD: between
// the base plate and the underside of the board's components (report:
// "electronics space"). No driver, regulator or expansion board is selected,
// so nothing is shaped for a particular board: the base plate carries a grid
// of pilot holes for screws, stand-offs and cable ties.
//
// The base plate is the service panel. It sits INSIDE the body's walls, flush
// with their lower edge, so the bottom of the attachment stays one flat plane
// (countersunk screws). Lift the attachment off the toy, turn it over, four
// screws: the electronics come out on the plate.
include <../config.scad>
use <../lib/util.scad>

function electronics_space() = [2 * x_c, cavity_depth, z_elec_top - base_t];

module base_plate() {
    color(c_base) difference() {
        rbox([-x_c + fit_clr, y_cav_front + fit_clr, 0], [x_c - fit_clr, y_cav_rear - fit_clr, base_t], 1.5);
        // screws into the body's posts, countersunk from below
        for (p = base_posts) {
            zcyl(screw_clear_d, -1, base_t + 1, p);
            translate([p[0], p[1], -0.01]) cylinder(d1 = screw_head_d + 0.4, d2 = screw_clear_d, h = 1.6);
        }
        // grid of pilot holes for boards, stand-offs and cable ties
        nx = floor((x_c - 12) / tray_pitch);
        ny = floor((cavity_depth / 2 - 12) / tray_pitch);
        for (i = [-nx : nx], j = [-ny : ny]) zcyl(screw_pilot_d, -1, base_t + 1, [i * tray_pitch, cyd_y + j * tray_pitch]);
        // ventilation along the rear edge
        vent_slots_y([-x_c + 14, y_cav_rear - 9], [x_c - 14, y_cav_rear - 3.5], -1, base_t + 1, vent_w, vent_gap);
    }
}

// Posts in the body that take the base plate screws (added to the body).
module base_posts_add() {
    for (p = base_posts) zcyl(8, base_t, deck_z + 0.01, p);
}
module base_posts_cut() {
    for (p = base_posts) zcyl(screw_pilot_d, base_t - 1, base_t + 10, p);
}

base_plate();
