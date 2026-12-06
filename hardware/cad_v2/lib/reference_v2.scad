// Sketch-O-Tron V2 — reference geometry (SOT-MECH-011). NOTHING HERE IS A PRINTABLE PART.
//
// The objects V2 is designed around, drawn from config_v2.scad only: the toy with its knobs, the drawing
// window boundary (a PLACEHOLDER until measured), the clamping band the brief allows (front edge to the
// window), motor envelopes, gear pitch circles and the CYD with its connectors. Every module takes its
// position from the toy's own datum (X = 0 centre line, Y = 0 front edge, Z = 0 its lowest point).
include <../config_v2.scad>
use <../../cad/lib/util.scad>   // V1 helpers (box, rrect, gear2d): read only, not changed by V2

// Flat text label lying on a plane at height z.
module label(s, p, z, size = 4, halign = "center", col = "black") {
    color(col) translate([p[0], p[1], z]) linear_extrude(0.2) text(s, size = size, halign = halign, valign = "center");
}

// The toy: body from its flat back to its face, the measured ridge under the back. Translucent.
module toy_ref() {
    color(c_toy) difference() {
        translate([0, 0, ridge_h]) linear_extrude(toy_t - ridge_h) rrect([-toy_side, 0], [toy_side, toy_d], toy_corner_r);
        // the window region is drawn separately
    }
    // ridge: a ring ridge_in in from the edge (outer face), ridge_w wide, ridge_h high (owner's measurement)
    color(c_toy) linear_extrude(ridge_h) difference() {
        rrect([-toy_side + ridge_in, ridge_in], [toy_side - ridge_in, toy_d - ridge_in], 1);
        rrect([-toy_side + ridge_in + ridge_w, ridge_in + ridge_w], [toy_side - ridge_in - ridge_w, toy_d - ridge_in - ridge_w], 1);
    }
}

// The drawing window: PLACEHOLDER position and size (magenta outline), never to be covered.
module window_ref() {
    color(c_window) translate([0, 0, z_face]) linear_extrude(0.2)
        translate([-window_x0, window_y0]) square([2 * window_x0, window_h]);
    color(c_ph) translate([0, 0, z_face]) linear_extrude(0.4) difference() {
        offset(0.8) translate([-window_x0, window_y0]) square([2 * window_x0, window_h]);
        translate([-window_x0, window_y0]) square([2 * window_x0, window_h]);
    }
}

// The two knobs (reference diameter and height) and their axes.
module knobs_ref() {
    for (s = [-1, 1]) {
        color("white") translate([s * knob_x, knob_y, z_face]) cylinder(d = knob_d, h = knob_h);
        color("black") translate([s * knob_x, knob_y, -2]) cylinder(d = 0.8, h = z_knob_top + 12);
    }
}

// The clamping band the brief allows: the toy's face from its front edge back to the window boundary,
// less a keep-out round each knob as large as V1's gear cover (the band's rear edge is a PLACEHOLDER).
module clamp_band_ref() {
    r_keep = tip_r(gear_module, z_knob_v1) + gear_clear + skin;
    color(c_band, 0.55) translate([0, 0, z_face + 0.05]) linear_extrude(0.3) difference() {
        translate([-toy_side, 0]) square([toy_w, clamp_band]);
        for (s = [-1, 1]) translate([s * knob_x, knob_y]) circle(r = r_keep);
    }
}

// A stepper motor envelope standing shaft up with its bottom face at z0: body, boss, shaft, hole circle marks.
module motor_ref(body, len, boss_d, boss_h, shaft_d, shaft_len, pitch, col, z0 = 0) {
    color(col, 0.8) translate([-body / 2, -body / 2, z0]) cube([body, body, len]);
    color(col) translate([0, 0, z0 + len]) cylinder(d = boss_d, h = boss_h);
    color("silver") translate([0, 0, z0 + len]) cylinder(d = shaft_d, h = boss_h + shaft_len);
    color("black") for (x = [-1, 1], y = [-1, 1]) translate([x * pitch / 2, y * pitch / 2, z0 + len]) cylinder(d = 3, h = 0.3);
}

// A gear as a flat outline at height z (for layout pictures; not a part).
module gear_ref(m, z, col, zlevel) {
    color(col, 0.9) translate([0, 0, zlevel]) linear_extrude(1.0) gear2d(m, z, gear_pressure, gear_backlash);
    color("black") translate([0, 0, zlevel + 1.0]) linear_extrude(0.2) difference() { circle(r = pitch_r(m, z) + 0.15); circle(r = pitch_r(m, z) - 0.15); }
}

// The largest knob gear the PLACEHOLDER window allows: tip circle with a V1-style cover (solid ring) and bare (thin ring).
module knob_limit_ref(sx) {
    translate([sx * knob_x, knob_y, z_face + 0.6]) color(c_ph) linear_extrude(0.3) {
        difference() { circle(r = knob_tip_max_cov + 0.3); circle(r = knob_tip_max_cov); }
        difference() { circle(r = knob_tip_max_bare + 0.15); circle(r = knob_tip_max_bare - 0.15); }
    }
}

// The CYD as V1 places it (cyd_flip false): USB receptacle (red) on the +X end, microSD (blue) on the
// edge toward the user. Board centre at [0, cyd_study_y], PCB top face at z_pcb.
module cyd_ref(z_pcb) {
    translate([0, cyd_study_y, 0]) rotate(cyd_flip ? 180 : 0) {
        color("#1f6f3a") translate([-cyd_pcb_l / 2, -cyd_pcb_w / 2, z_pcb - cyd_pcb_t]) cube([cyd_pcb_l, cyd_pcb_w, cyd_pcb_t]);
        color("#222") translate([-cyd_lcd_l / 2, -cyd_lcd_w / 2, z_pcb]) cube([cyd_lcd_l, cyd_lcd_w, cyd_lcd_h]);
        color(c_usb) translate([cyd_pcb_l / 2 - 5.5 + 0.6, cyd_usb_offset - cyd_usb_w / 2, z_pcb - cyd_pcb_t - cyd_usb_h]) cube([5.5, cyd_usb_w, cyd_usb_h]);
        color(c_sd) translate([cyd_sd_x0, -cyd_pcb_w / 2, z_pcb - cyd_pcb_t - cyd_sd_h]) cube([cyd_sd_x1 - cyd_sd_x0, 15, cyd_sd_h]);
    }
}
