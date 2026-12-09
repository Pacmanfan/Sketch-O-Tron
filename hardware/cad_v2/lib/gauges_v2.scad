// Sketch-O-Tron V2 — the gauges printed before the parts (SOT-MECH-011, REQ-CHAT-20261208-003).
//
// The owner chose "gauges first": small, quick prints that check on the real toy and the real motor the
// values the V2 parts rest on but nobody has measured ([A], [R] and [P] in config_v2.scad). Each gauge reads
// a value off directly; the readings go into config_v2.scad and `build_v2.py check` then shows what moves.
//
//   gauge_toy()     a plate that drops over both knobs and lies on the toy's face. Ten slots show the toy's
//                   front edge (3), the drawing window's near edge (3), the window's side edges (2) and the
//                   toy's sides (2) against engraved scales. Every scale reads millimetres FROM THE KNOB AXES,
//                   the gauge's own reference (their spacing, 189.5, is measured):
//                     EDGE     the toy's front edge in front of the knob axes          -> knob_y          (M-A6)
//                     WINDOW   the window's near edge behind the knob axes             -> window_y0 = EDGE + WINDOW (M-A5)
//                     W-SIDE   the window's side edge inboard of the knob axis         -> window_margin_x = SIDE + W-SIDE (M-A5)
//                     SIDE     the toy's side outboard of the knob axis                -> toy_w = 189.5 + SIDE left + SIDE right (M-A1)
//                   Its knob holes have the knob gear's socket clearance: if it drops over the knobs, the
//                   sockets do too. If it rocks on a collar at a knob's base, that is a reading too (M-A7).
//   gauge_motor()   the motor carrier's plate with its two corner walls, as the cartridge has them, and beside
//                   it the pinion with its teeth trimmed off. Four M3 screws through the plate into the motor
//                   check the hole square (mot_hole_pitch, M-C5), the bore takes the boss (M-C6), the walls
//                   the body; the trimmed pinion checks the keyed bore's fit on the shaft's flat and the set
//                   screw in its short insert that bears on it. A post beside it, as the chassis has them,
//                   takes one long insert (insert_hole_d, insert_len: M-H2): the chassis holds twelve.
//   gauge_display() the dash round the display, cut out of the dash itself and lying on its face: the board
//                   screwed to its four posts (short M3 inserts) shows whether the opening lies over the
//                   screen's active area (cyd_window, A-08, M-E4) and the panel's pocket takes the panel.
// They lie on the bed as they are drawn (Z = 0 the bed).
include <../config_v2.scad>
use <../../cad/lib/util.scad>
use <parts_v2.scad>
use <skin_v2.scad>

// ------------------------------------------------------------------------------------------- scales
// A scale in its own frame: a slot along local +Y, ticks every 1 mm on its right (long every 5, medium on the
// even values), and the values that are multiples of 5 beside the long ticks.
// vals: the whole values to mark; pos: [a, b] with position u = a + b * v
// ang, flip: how the scale is placed (place()); the text is turned back so that it stands upright and reads
// from the front of the toy.
module upright(ang, flip) mirror([flip ? 1 : 0, 0]) rotate(-ang) children();
module scale_2d(vals, pos, ang = 0, flip = false) {
    w = gauge_slot_w;
    for (v = vals) let(u = pos[0] + pos[1] * v, long = v % 5 == 0)
        translate([w / 2 + 0.5, u - gauge_tick[0] / 2]) square([long ? 4.2 : v % 2 == 0 ? 3.0 : 1.8, gauge_tick[0]]);
    for (v = vals) if (v % 5 == 0) let(u = pos[0] + pos[1] * v)
        translate([w / 2 + 8.0, u]) upright(ang, flip) text(str(v), size = gauge_text, font = gauge_font, halign = "center", valign = "center");
}
module slot_2d(u0, u1) translate([-gauge_slot_w / 2, u0]) square([gauge_slot_w, u1 - u0]);
// a scale placed on the plate: origin p, local +Y along `ang` (degrees from the toy's +Y), mirrored for the left side
module place(p, ang, flip = false) translate(p) rotate(ang) mirror([flip ? 1 : 0, 0]) children();

// the toy gauge's scales: [origin, angle, flip, values, [a, b], u0, u1, name, name beyond u1 (true) or before
// u0]. Positions are in the toy's coordinates of config_v2.scad; the values read from the knob axes.
function toy_scales() = let(ky = knob_y, kx = knob_x, edge = [for (v = [13 : 24]) v], win = [for (v = [19 : 35]) v],
        wside = [for (v = [5 : 17]) v], side = [for (v = [13 : 25]) v])
    concat(
        // the front edge, at three places: value v at Y = knob_y - v
        [for (x = [-55, 0, 55]) [[x, 0], 0, false, edge, [ky, -1], ky - 24.6, ky - 12.4, "EDGE", true]],
        // the window's near edge, at three places: value v at Y = knob_y + v
        [for (x = [-40, 0, 40]) [[x, 0], 0, false, win, [ky, 1], ky + 18.4, ky + 35.6, "WINDOW", true]],
        // the window's side edges, left and right, along X: value v at |X| = knob_x - v
        [for (s = [-1, 1]) [[0, 54], s * -90, s < 0, wside, [kx, -1], kx - 17.6, kx - 4.4, "W-SIDE", true]],
        // the toy's sides, along X: value v at |X| = knob_x + v
        [for (s = [-1, 1]) [[0, 40], s * -90, s < 0, side, [kx, 1], kx + 12.4, kx + 25.6, "SIDE", false]]);

module gauge_toy() {
    hw = gauge_half_w;
    hole = knob_d + 2 * knob_clr_v2;
    difference() {
        linear_extrude(gauge_t) rrect([-hw, gauge_y[0]], [hw, gauge_y[1]], 6);
        for (s = [-1, 1]) translate([s * knob_x, knob_y, -1]) cylinder(d = hole, h = gauge_t + 2, $fn = 120);
        for (sc = toy_scales()) place(sc[0], sc[1], sc[2]) {
            translate([0, 0, -1]) linear_extrude(gauge_t + 2) slot_2d(sc[5], sc[6]);
            translate([0, 0, gauge_t - gauge_tick[1]]) linear_extrude(1) scale_2d(sc[3], sc[4], sc[1], sc[2]);
            // the scale's name at one end of its slot, upright
            translate([0, sc[8] ? sc[6] + 2.6 : sc[5] - 2.6, gauge_t - gauge_tick[1]]) linear_extrude(1) upright(sc[1], sc[2])
                text(sc[7], size = gauge_text, font = gauge_font, halign = sc[1] == 0 ? "center" : (sc[8] != (sc[1] > 0)) ? "left" : "right", valign = "center");
        }
        // the gauge's name and what to do with it
        translate([0, 27, gauge_t - gauge_tick[1]]) linear_extrude(1) {
            text("V2 TOY GAUGE", size = 5, font = gauge_font, halign = "center", valign = "center");
            translate([0, -7]) text("read the number at each edge (mm from the knob axes)", size = 2.6, font = gauge_font, halign = "center", valign = "center");
        }
    }
}

// ------------------------------------------------------------------------------------------- motor gauge
// in the motor's frame of lib/parts_v2.scad, as the cartridge is drawn (the right side's)
function mg_xi() = mot_body / 2 + bay_clr + wall;         // the carrier toward the middle, wall included
function mg_xo() = mot_body / 2 + bay_clr;                // outboard: the motor's side and its clearance
function mg_y0() = -(mot_body / 2 + bay_clr + wall);      // the front wall's outer face
function mg_y1() = mot_body / 2 + bay_clr;
module gauge_motor() {
    plate = 2.5;
    difference() {
        union() {
            linear_extrude(plate) rrect([-mg_xi(), mg_y0()], [mg_xo(), mg_y1()], 3);
            // the two walls of the cartridge: toward the middle and at the front, with the body's clearance (the
            // front one stops short of the plate's outboard corner, so that the two outlines meet nowhere on a curve)
            linear_extrude(plate + gauge_wall_h) intersection() {
                rrect([-mg_xi(), mg_y0()], [mg_xo(), mg_y1()], 3);
                union() {
                    translate([-mg_xi() - 1, mg_y0() - 1]) square([mg_xi() + mg_xo() - 3.5 + 1, wall + 1]);
                    translate([-mg_xi() - 1, mg_y0() - 1]) square([wall + 1, mg_y1() - mg_y0() + 2]);
                }
            }
        }
        translate([0, 0, -1]) cylinder(d = mot_boss_d + 0.6, h = plate + 2, $fn = 120);
        for (a = [-1, 1], b = [-1, 1]) translate([a * mot_hole_pitch / 2, b * mot_hole_pitch / 2, -1]) cylinder(d = m3_clear_d, h = plate + 2, $fn = 32);
        translate([4, mg_y1() - 4.5, plate - 0.5]) linear_extrude(1) text(str(mot_hole_pitch), size = 3.5, font = gauge_font, halign = "center", valign = "center");
    }
    // a post with a long insert's hole, as the dash's posts on the console floor
    translate([mg_xo() + 14, mg_y0() + insert_hole_d / 2 + insert_wall, 0]) difference() {
        cylinder(d = insert_hole_d + 2 * insert_wall, h = insert_len + 2.5, $fn = 40);
        translate([0, 0, 2.5 - 0.3]) cylinder(d = insert_hole_d, h = insert_len + 1, $fn = 24);
    }
    // the pinion with its teeth trimmed off, as it is printed (the gear's face on the bed)
    translate([mg_xo() + 14, 0, pinion_z1]) rotate([180, 0, 0]) intersection() {
        translate([-knob_x, -motor_y, 0]) pinion(1);
        cylinder(d = pinion_hub_d, h = 100, $fn = 96);
    }
}
// the display gauge: the dash round the display in the display's frame, its face cut flat trim_seat below
// the dash's surface (the frame's seat would leave a ledge over nothing on the bed), turned face down
module gauge_display() rotate([180, 0, 0]) intersection() {
    rotate([-dash_angle, 0, 0]) translate([0, -cyd_yc, -dash_z(cyd_yc)]) dash();
    translate([0, 0, -30]) linear_extrude(30 - trim_seat) rrect([-cyd_hole_dx / 2 - 6, -cyd_hole_dy / 2 - 4], [cyd_hole_dx / 2 + 6, cyd_hole_dy / 2 + 4], 4);
}
