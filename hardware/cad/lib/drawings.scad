// Sketch-O-Tron CAD — dimensioned reference drawings (2D), revision 2.
// sheet = "top" | "front" | "side". Outlines are projections and sections of
// the model; every figure is computed from config.scad, so a drawing cannot
// disagree with the model — and is exactly as verified as config.scad says
// its inputs are ([R] = unverified reference value).
include <../config.scad>
use <../assemblies/complete_assembly.scad>

sheet = "side";
txt = 3.4;

module seg(p, q) { hull() { translate(p) circle(0.18); translate(q) circle(0.18); } }
module dim_h(x0, x1, y, y_from, label = undef) {
    seg([x0, y], [x1, y]);
    for (x = [x0, x1]) { seg([x, y_from], [x, y + sign(y - y_from) * 1.5]); translate([x, y]) rotate(45) square(1.4, center = true); }
    translate([(x0 + x1) / 2, y + 1.2]) text(is_undef(label) ? str(round(abs(x1 - x0) * 10) / 10) : label, size = txt, halign = "center");
}
module dim_v(y0, y1, x, x_from, label = undef) {
    seg([x, y0], [x, y1]);
    for (y = [y0, y1]) { seg([x_from, y], [x + sign(x - x_from) * 1.5, y]); translate([x, y]) rotate(45) square(1.4, center = true); }
    translate([x - 1.2, (y0 + y1) / 2]) rotate(90) text(is_undef(label) ? str(round(abs(y1 - y0) * 10) / 10) : label, size = txt, halign = "center");
}
module outline(w = 0.35) { difference() { offset(delta = w / 2) children(); offset(delta = -w / 2) children(); } }
module title(s, p) { translate(p) text(s, size = 4); }
function r1(v) = round(10 * v) / 10;
x_max = clamp_x + frame_x1;

if (sheet == "top") {
    color("#c9d6e3") projection() attachment(0, false);
    outline() translate([-eas_w / 2, 0]) square([eas_w, eas_h]);
    for (s = [-1, 1]) { outline() translate([s * knob_x, knob_y]) circle(d = knob_d); outline(0.25) translate([s * motor_x, motor_y]) square(motor_body, center = true); }
    dim_h(-x_max, x_max, y_front - 22, y_front, str("overall ", r1(2 * x_max)));
    dim_h(-x_out, x_out, y_front - 12, y_front, str("body ", r1(2 * x_out)));
    dim_h(-eas_w / 2, eas_w / 2, eas_h + 8, eas_h, str("toy ", eas_w, " [R]"));
    dim_h(-knob_x, knob_x, eas_h + 18, knob_y, str("knob spacing ", knob_spacing, " [R]"));
    dim_v(y_front, 0, -x_max - 10, -x_out, str(r1(-y_front)));
    dim_v(0, knob_y + r_cover_knob, -x_max - 10, -x_max, str(r1(knob_y + r_cover_knob)));
    dim_v(motor_y, knob_y, x_max + 12, knob_x, str("gear centres ", r1(drive_centre)));
    dim_v(0, knob_y, x_max + 24, knob_x, str(knob_y, " [R]"));
    title("TOP VIEW  -  concept, not for production  -  [R] = unverified reference value", [-x_max, y_front - 36]);
} else if (sheet == "front") {
    color("#c9d6e3") projection() rotate([-90, 0, 0]) attachment(0, false);
    outline() translate([-eas_w / 2, toy_lift]) square([eas_w, eas_t]);
    seg([-x_max - 30, 0], [x_max + 34, 0]);
    dim_h(-x_max, x_max, cap_top + 14, cap_top, str("overall ", r1(2 * x_max)));
    dim_h(switch_x, jack_x, cap_top + 5, switch_z, str("switch - jack ", r1(abs(jack_x - switch_x))));
    dim_v(0, deck_top, -x_max - 8, -x_out, str("deck ", r1(deck_top)));
    dim_v(0, cover_top, -x_max - 20, -x_max, str("covers ", r1(cover_top)));
    dim_v(0, cap_top, x_max + 8, motor_x, str("shaft caps ", r1(cap_top)));
    dim_v(toy_lift, z_face, x_max + 20, eas_w / 2, str("toy ", eas_t, " [R]"));
    dim_v(0, toy_lift, x_max + 30, eas_w / 2, str(toy_lift));
    title("FRONT VIEW (from the user); the line is the table  -  concept, not for production", [-x_max, -14]);
} else {
    // side view: Y to the right, Z up; filled = silhouette of the attachment; outlines = toy, knob, motor
    color("#c9d6e3") projection() rotate([-90, 0, 0]) rotate([0, 0, -90]) attachment(0, false);
    outline() translate([0, toy_lift]) square([eas_h, eas_t]);
    outline() translate([knob_y - knob_d / 2, z_face]) square([knob_d, knob_h]);
    outline(0.25) translate([motor_y - motor_body / 2, toy_lift]) square([motor_body, motor_len]);
    seg([y_front - 30, 0], [eas_h + 12, 0]);
    dim_h(y_front, 0, cap_top + 8, deck_top, str(r1(-y_front)));
    dim_h(motor_y, knob_y, cap_top + 18, cap_top, str("gear centres ", r1(drive_centre)));
    dim_v(0, deck_top, y_front - 8, y_front, str("deck / screen ", r1(deck_top)));
    dim_v(0, cover_top, y_front - 20, y_front, str("covers ", r1(cover_top)));
    dim_v(0, cap_top, y_front - 32, y_front, str("shaft caps ", r1(cap_top)));
    dim_v(toy_lift, deck_z, y_front - 44, motor_y - motor_body / 2, str("motor ", motor_len, " [V]"));
    dim_v(toy_lift, z_face, 70, 60, str("toy ", eas_t, " [R]"));
    dim_v(0, toy_lift, 96, 60, str("lift ", toy_lift));
    dim_v(0, z_knob_top, 84, knob_y + knob_d / 2, str("knob top ", z_knob_top, " [R]"));
    title("SIDE VIEW (from the right); the line is the table; outlines: toy, knob, motor  -  concept, not for production", [y_front - 44, -14]);
}
