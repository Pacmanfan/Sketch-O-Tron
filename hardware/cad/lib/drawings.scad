// Sketch-O-Tron CAD — dimensioned reference drawings (2D).
// sheet = "top" | "front" | "side". The outline is a projection of the
// assembled printed parts; the toy is drawn as a thin outline. Every figure
// is computed from config.scad — the drawing cannot disagree with the model,
// and it is exactly as verified as config.scad says its inputs are.
include <../config.scad>
use <../assemblies/complete_assembly.scad>

sheet = "top";
txt = 3.6;

module arrow_line(p, q) { hull() { translate(p) circle(0.18); translate(q) circle(0.18); } }
// Horizontal dimension between x0 and x1 drawn at height y (witness lines from y_from).
module dim_h(x0, x1, y, y_from, label = undef) {
    arrow_line([x0, y], [x1, y]);
    for (x = [x0, x1]) { arrow_line([x, y_from], [x, y + sign(y - y_from) * 1.5]); translate([x, y]) rotate(45) square(1.4, center = true); }
    translate([(x0 + x1) / 2, y + 1.2]) text(is_undef(label) ? str(round(abs(x1 - x0) * 10) / 10) : label, size = txt, halign = "center");
}
// Vertical dimension between y0 and y1 drawn at x.
module dim_v(y0, y1, x, x_from, label = undef) {
    arrow_line([x, y0], [x, y1]);
    for (y = [y0, y1]) { arrow_line([x_from, y], [x + sign(x - x_from) * 1.5, y]); translate([x, y]) rotate(45) square(1.4, center = true); }
    translate([x - 1.2, (y0 + y1) / 2]) rotate(90) text(is_undef(label) ? str(round(abs(y1 - y0) * 10) / 10) : label, size = txt, halign = "center");
}
module outline(w = 0.35) { difference() { offset(delta = w / 2) children(); offset(delta = -w / 2) children(); } }
module title(s, p) { translate(p) text(s, size = 4.2); }

if (sheet == "top") {
    color("#9fb3c8") projection() assembly(0, false);
    outline() translate([-eas_w / 2, 0]) square([eas_w, eas_h]);
    for (s = [-1, 1]) outline() translate([s * knob_x, knob_y]) circle(d = knob_d);
    dim_h(-x_out, x_out, y_front - 14, y_front, str("overall ", round(20 * x_out) / 10));
    dim_h(-eas_w / 2, eas_w / 2, eas_h + 8, eas_h, str("toy ", eas_w, " [R]"));
    dim_h(-knob_x, knob_x, y_front - 26, knob_y, str("knob spacing ", knob_spacing, " [R]"));
    dim_h(-console_half_w, console_half_w, y_front - 6, y_front, str("console ", 2 * console_half_w));
    dim_v(y_front, 0, -x_out - 10, -x_out, str(round(-10 * y_front) / 10));
    dim_v(0, y_drive_end, -x_out - 10, -x_out, str(round(10 * y_drive_end) / 10));
    dim_v(motor_y, knob_y, x_out + 12, knob_x, str("motor-knob ", round(10 * drive_centre) / 10));
    dim_v(0, knob_y, x_out + 24, knob_x, str(knob_y, " [R]"));
    title("TOP VIEW  -  concept, not for production  -  [R] = unverified reference value", [-x_out, y_front - 40]);
} else if (sheet == "front") {
    color("#9fb3c8") projection() rotate([-90, 0, 0]) assembly(0, false);
    outline() translate([-eas_w / 2, 0]) square([eas_w, eas_t]);
    arrow_line([-x_out - 30, z_desk], [x_out + 30, z_desk]);
    dim_h(-x_out, x_out, console_top + 16, console_top, str("overall ", round(20 * x_out) / 10));
    dim_h(-console_half_w, console_half_w, console_top + 6, console_top, str("console ", 2 * console_half_w));
    dim_v(z_desk, console_top, -x_out - 10, -x_out, str(round(10 * (console_top - z_desk)) / 10));
    dim_v(z_desk, cover_top, x_out + 10, x_out, str(round(10 * (cover_top - z_desk)) / 10));
    dim_v(z_desk, plate_z, x_out + 22, x_out, str("motor face ", round(10 * (plate_z - z_desk)) / 10));
    dim_v(0, eas_t, -x_out - 22, -eas_w / 2, str("toy ", eas_t, " [R]"));
    title("FRONT VIEW (from the user)  -  concept, not for production", [-x_out, z_desk - 14]);
} else {
    // side view: Y to the right, Z up
    color("#c9d6e3") projection() rotate([-90, 0, 0]) rotate([0, 0, -90]) assembly(0, false);
    // section through the centre plane (X = 0): console, bridge, tray
    color("#35506e") translate([0, 0, 1]) projection(cut = true) rotate([-90, 0, 0]) rotate([0, 0, -90]) assembly(0, false);
    outline() translate([0, 0]) square([eas_h, eas_t]);
    arrow_line([y_front - 30, z_desk], [eas_h + 10, z_desk]);
    dim_h(y_front, 0, console_top + 8, console_top, str(round(-10 * y_front) / 10));
    dim_h(0, y_drive_end, console_top + 8, cover_top, str(round(10 * y_drive_end) / 10));
    dim_h(motor_y, knob_y, console_top + 20, console_top, str("motor-knob ", round(10 * drive_centre) / 10));
    dim_v(z_desk, console_top, y_front - 10, y_front, str(round(10 * (console_top - z_desk)) / 10));
    dim_v(z_face, z_knob_top, eas_h + 6, knob_y, str("knob ", knob_h, " [R]"));
    translate([y_front - 4, z_rim - 12]) text(str("display ", display_tilt, " deg from vertical"), size = txt, halign = "right");
    title("SIDE VIEW (from the right), dark = section through the centre plane  -  concept, not for production", [y_front - 20, z_desk - 14]);
}
