// Sketch-O-Tron CAD — how the attachment holds on to the toy.
//
// Concept: the attachment is lowered over the toy's bottom edge.
//   * Rigid LOCATING surfaces take every working load: the bottom-edge wall
//     (Y), the two side cheeks (X and the motor torque reaction) and the
//     stops under the drive plates that rest on the toy's front face (Z).
//   * Six compliant CLIPS (four on the bottom-edge wall, one in each cheek)
//     only keep the attachment from lifting off: each is a horizontal beam
//     with a nose that snaps under the toy's back edge. The beams bend in the
//     plane of the print layers, the strong direction for FDM.
//   * Replaceable contact pads (TPU) sit in shallow recesses.
// Nothing here depends on flexible filament: with use_pads = false the
// printed faces touch the toy directly.
include <../config.scad>
use <../lib/util.scad>

z_clip_top = z_desk + clip_h;          // top of the clip beams
nose_reach = edge_gap + clip_nose;     // nose length measured from the wall face
nose_rise  = clip_nose / tan(30);      // lead-in ramp: 30 degrees from the insertion direction

// Nose cross-section: X = out of the wall toward the toy, Y = up; origin at desk level on the wall face.
module clip_nose2d() {
    polygon([[0, 0], [nose_reach, nose_rise], [nose_reach, clip_nose_t - 0.5 + clip_preload], [0, clip_nose_t + clip_preload]]);
}

// --- clips on the bottom-edge wall (beam along +X, centred on xc) ----------
module edge_clip_cut(xc) {
    x0 = xc - clip_len / 2;  x1 = xc + clip_len / 2;
    // free space behind the beam (also frees it from the floor)
    box([x0, y_wall_back - clip_relief, z_desk - 1], [x1 + clip_slot, y_wall_face - clip_t, z_clip_top + clip_slot]);
    // slot above the beam and at its free end
    box([x0, y_wall_back - 0.1, z_clip_top], [x1 + clip_slot, y_wall_face + 0.1, z_clip_top + clip_slot]);
    box([x1, y_wall_back - 0.1, z_desk - 1], [x1 + clip_slot, y_wall_face + 0.1, z_clip_top + clip_slot]);
}
module edge_clip_nose(xc) {
    x1 = xc + clip_len / 2;
    translate([x1 - 8, y_wall_face, z_desk]) rotate([90, 0, 90]) linear_extrude(8) clip_nose2d();
}

// --- side cheeks (right side; mirror for the left) -------------------------
cheek_y0 = 4;   // root of the cheek clip beam
module cheek_solid() {
    rbox([x_cheek, y_wall_back, z_desk], [x_out, cheek_len, cheek_h], 2);
}
module cheek_cut() {
    box([x_cheek + clip_t, cheek_y0, z_desk - 1], [x_out + 1, cheek_len + 1, z_clip_top + clip_slot]);
    box([x_cheek - 0.1, cheek_y0, z_clip_top], [x_out + 1, cheek_len + 1, z_clip_top + clip_slot]);
    // pad recess on the rigid part of the cheek
    if (use_pads) box([x_cheek - 0.1, cheek_len / 2 - pad_l / 4, z_clip_top + 3], [x_cheek + pad_t - pad_proud, cheek_len / 2 + pad_l / 4, z_clip_top + 3 + pad_w]);
}
module cheek_nose() {
    translate([x_cheek, cheek_len - 8, z_desk]) rotate([90, 0, 180]) linear_extrude(8) clip_nose2d();
}

// --- contact pad recesses in the bottom-edge wall --------------------------
pad_x = [-95, -60, -25, 25, 60, 95];
module edge_pad_recesses() {
    if (use_pads) for (x = pad_x)
        box([x - pad_l / 2, y_wall_face - (pad_t - pad_proud), z_clip_top + 4], [x + pad_l / 2, y_wall_face + 0.1, z_clip_top + 4 + pad_w]);
}

// --- printable pads (TPU) ---------------------------------------------------
module contact_pad() { color(c_pad) box([0, 0, 0], [pad_l, pad_w, pad_t]); }
module contact_pad_half() { color(c_pad) box([0, 0, 0], [pad_l / 2, pad_w, pad_t]); }   // cheeks
module contact_pad_small() { color(c_pad) box([0, 0, 0], [8, 8, pad_t]); }              // front-face stops

// Pads in their assembled positions (for the previews).
module pads_assembled() {
    color(c_pad) {
        for (x = pad_x) box([x - pad_l / 2, y_wall_face - (pad_t - pad_proud), z_clip_top + 4], [x + pad_l / 2, 0, z_clip_top + 4 + pad_w]);
        both_sides() box([eas_w / 2, cheek_len / 2 - pad_l / 4, z_clip_top + 3], [x_cheek + pad_t - pad_proud, cheek_len / 2 + pad_l / 4, z_clip_top + 3 + pad_w]);
    }
}

// Stand-alone view of the retention geometry (part of the bridge).
module retention_demo() {
    difference() {
        union() {
            box([-x_out, y_wall_back, z_desk], [x_out, y_wall_face, z_rim]);
            both_sides() cheek_solid();
        }
        for (x = clip_x) edge_clip_cut(x);
        both_sides() cheek_cut();
        edge_pad_recesses();
    }
    for (x = clip_x) edge_clip_nose(x);
    both_sides() cheek_nose();
}

retention_demo();
