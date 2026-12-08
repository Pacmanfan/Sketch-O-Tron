// Sketch-O-Tron V2 — the parts of the concept model (SOT-MECH-011). NOTHING HERE IS A PRINTABLE PART YET:
// the model rests on assumed values ([A] in config_v2.scad, documentation/assumptions_v2.md).
//
// Each module draws one part in place, in the toy's coordinates (X = 0 centre line, Y = 0 the toy's front
// edge, Z = 0 its lowest point). Printed parts are cut out of the one body surface of lib/skin_v2.scad:
//   chassis()      lower body: console tub, the wall the toy stands against, bottom plate with its locating
//                  ribs, side walls, the plate's tongue under the toy with the kickstand hinge, the card's recess
//   dash()         fixed top of the console: the screen's opening, the front halves of the gear housings
//   hood()         the removable upper clamp section: lip on the toy's face, rear halves of the gear housings
//   knob_gear(s), pinion(s), motor_cartridge(s), kickstand(angle), belly_hatch(), side panels, trim
// Reference objects (toy, CYD, button, sockets, modules, cables) are drawn by the other modules.
// `cut` removes one side of every part separately, so that a section shows each part in its own colour.
// What the parts must not do to each other is checked: assembly_v2.scad, scene "check" (build_v2.py check).
include <../config_v2.scad>
use <skin_v2.scad>
use <../../cad/lib/util.scad>
use <../../cad/fonts/racingsansone/RacingSansOne-Regular.ttf>

cut = "none";        // [D] "none", or a section: "knob" (through the right knob's axis) or "mid" (through the centre line)
cut_slab = 45;       // [D] a section keeps this much behind its plane, so that what lies further away does not show through

// what a section removes: everything in front of its plane (X greater) and everything beyond the slab
module cutter() {
    x = cut == "knob" ? knob_x : 0;
    translate([x, -300, -150]) cube([400, 700, 400]);
    translate([x - cut_slab - 400, -300, -150]) cube([400, 700, 400]);
}
// a part in its colour; with a section active the cut face keeps that colour
module P(col) {
    color(col) if (cut == "none") children(); else difference() { union() children(); cutter(); }
}

// ------------------------------------------------------------------------------------------- helpers
// a disc with a rounded top edge
module rdisc(r, z0, z1, er) rotate_extrude() hull() {
    translate([0, z0]) square([r, 0.01]);
    translate([0, z1 - 0.01]) square([max(r - er, 0.01), 0.01]);
    translate([r - er, z1 - er]) circle(r = er);
}
// a round bar through a list of points
module tube(pts, d) for (i = [0 : len(pts) - 2]) hull() { translate(pts[i]) sphere(d = d, $fn = 16); translate(pts[i + 1]) sphere(d = d, $fn = 16); }
// the frame of the tilted dash: local X = X, local Y up the slope, local Z out of the surface.
// on_dash(): at the display's centre; on_dash_at(p): at the point of the dash above [X, Y]
module on_dash() translate([0, cyd_yc, dash_z(cyd_yc)]) rotate([dash_angle, 0, 0]) children();
module on_dash_at(p) translate([p[0], p[1], dash_z(p[1])]) rotate([dash_angle, 0, 0]) children();
// a point given in the display's frame, in the toy's coordinates
function dash_pt(p) = [p[0], cyd_yc + p[1] * cos(dash_angle) - p[2] * sin(dash_angle), dash_z(cyd_yc) + p[1] * sin(dash_angle) + p[2] * cos(dash_angle)];
// a shape drawn in (Y, Z) becomes a solid along X
module yz(h) rotate([90, 0, 90]) linear_extrude(height = h, center = true, convexity = 4) children();

// ------------------------------------------------------------------------------------------- body solids
// the hood and the side walls stop in front of the drawing window; rounded corners in plan
module rear_cut(grow = 0) translate([0, 0, -100]) linear_extrude(250)
    rrect([-body_half_w - 0.01 - grow, -250], [body_half_w + 0.01 + grow, collar_rear_y + grow], collar_corner_r + grow);

// gear housing over one gear pair: round the knob gear, round the pinion and the motor's top, running out
// to a point on the dash
pin_pocket_z0 = motor_face_z - 5;      // [C] the housing and its pocket reach down past the motor's top
module pontoon(s) hull() {
    translate([s * knob_x, knob_y, 0]) rdisc(pont_r_knob, belt_z, pont_z, pont_edge_r);
    translate([s * knob_x, motor_y, 0]) rdisc(pont_r_pin, pin_pocket_z0, pont_z, pont_edge_r);
    translate([s * knob_x, -57, dash_z(-57) - 1.5]) sphere(r = 6);
}
module upper_all() {
    intersection() { pebble(0); above_belt(); rear_cut(); }
    for (s = [-1, 1]) intersection() { pontoon(s); above_belt(); }
}
// the console's inside: in front of the wall the toy stands against
module cavity() intersection() { pebble(wall); translate([-200, -300, -100]) cube([400, 300 - toy_gap - rear_wall, 300]); }
// the space the toy takes, with its clearances, open to the rear and upward to the hood's underside
module toy_pocket() translate([-toy_side - nest_clr_side, -toy_gap, 0]) cube([toy_w + 2 * nest_clr_side, 400, hood_under_z]);
// the gears' rooms in the dash and the hood: round the knob gear, round the pinion and the motor's top
// (which stands up into its housing), and the hole the hubcap shows through
module gear_pockets() for (s = [-1, 1]) {
    translate([s * knob_x, knob_y, belt_z - 0.01]) cylinder(r = pont_r_knob - skin, h = pont_z - skin - belt_z);
    translate([s * knob_x, motor_y, pin_pocket_z0]) cylinder(r = pont_r_pin - wall, h = pont_z - wall - pin_pocket_z0);
    translate([s * knob_x, knob_y, 0]) cylinder(r = hub_r + 0.8, h = 100);
}

// ------------------------------------------------------------------------------------------- hood
// Lifts straight off. Two lugs at the rear drop into the side walls and are held by the quarter-turn
// fasteners, in line with the felt strip; two lugs at the front only locate it; its front edge lies on a
// ledge of the dash.
function lug_x() = toy_side + nest_clr_side + 2.4;      // inner face of the lugs in the side walls
module lug(s, y, d, grow = 0) translate([s * (lug_x() + d[0] / 2), y, belt_z - d[2] / 2 - grow / 2 + 0.5])
    cube([d[0] + 2 * grow, d[1] + 2.5 * grow, d[2] + 1 + grow], center = true);
// the hood is a shell between its front beam and the beam that carries the felt
module hood_hollow() intersection() {
    pebble(wall);
    translate([-hood_felt[0] / 2, hood_beam_y, hood_under_z - 0.01]) cube([hood_felt[0], hood_felt_y - 1.5 - hood_beam_y, 100]);
}
module lock_bore() for (s = [-1, 1]) translate([s * (lug_x() - 1), lock_y, lock_z]) rotate([0, s * 90, 0]) cylinder(d = 5.6, h = 30, $fn = 24);
module hood() P(c_upper) difference() {
    union() {
        difference() {
            intersection() { upper_all(); translate([-200, hood_seam_y + 0.2, -100]) cube([400, 400, 300]); }
            toy_pocket(); cavity(); gear_pockets(); hood_hollow();
        }
        for (s = [-1, 1]) { lug(s, lock_y, lock_lug); lug(s, front_lug_y, front_lug); }
    }
    lock_bore();
}
// the felt strip under the hood: the only thing that presses on the toy's face
module hood_felt_strips() P(c_felt) translate([-hood_felt[0] / 2, hood_felt_y, z_face]) cube([hood_felt[0], hood_felt[1], hood_gap]);
// the chrome ring round each hubcap
module bezel_rings() P(c_chrome) for (s = [-1, 1]) translate([s * knob_x, knob_y, pont_z - 0.3])
    rotate_extrude() translate([hub_r + 0.8 + 2.4, 0]) scale([1, 0.6]) circle(r = 2.4, $fn = 24);
// the name, on the hood between the knobs
module badge() P(c_chrome) translate([0, 0, crest_z - 0.25]) linear_extrude(1.1) {
    translate([0.26, 16.5]) text("Sketch-O-Tron", size = 10.634, font = "Racing Sans One", halign = "center", $fs = 0.2, $fa = 4);
    translate([0.06, 16.5 - 9.16]) text("3000", size = 8.754, font = "Racing Sans One", halign = "center", $fs = 0.2, $fa = 4);
}
// the quarter-turn fasteners in the side walls
module hood_locks() P(c_chrome) for (s = [-1, 1]) translate([s * body_half_w, lock_y, lock_z]) rotate([0, s * 90, 0]) {
    difference() {
        translate([0, 0, -1.2]) rdisc(lock_head_d / 2, 0, 2.2, 1.2);
        translate([-0.7, -lock_head_d / 2 - 1, 0.3]) cube([1.4, lock_head_d + 2, 2]);
    }
    translate([0, 0, -body_half_w + lug_x() - 0.5]) cylinder(d = 5, h = body_half_w - lug_x() + 0.5, $fn = 24);
}

// ------------------------------------------------------------------------------------------- dash
module cyd_opening() on_dash() {
    translate([0, 0, -6]) linear_extrude(20) rrect([-cyd_window[0] / 2, -cyd_window[1] / 2], [cyd_window[0] / 2, cyd_window[1] / 2], 5);
    translate([-cyd_lcd_l / 2 - 0.4, -cyd_lcd_w / 2 - 0.4, -30]) cube([cyd_lcd_l + 0.8, cyd_lcd_w + 0.8, 30 - cyd_recess]);
}
// the ledge the hood's front edge lies on: it closes the seam from below
module hood_ledge() translate([-45, hood_seam_y - 6, top_raw(0, hood_seam_y) - wall - 0.25 - 2]) cube([90, 9.5, 2]);
module dash() P(c_upper) difference() {
    union() {
        difference() {
            intersection() { upper_all(); translate([-200, -400, -100]) cube([400, 400 + hood_seam_y - 0.2, 300]); }
            cavity(); gear_pockets();
        }
        hood_ledge();
    }
    cyd_opening();
}
// the shadow line of the seam between the dash and the hood
module seam_line() P(c_dark) translate([0, 0, -0.7]) intersection() { upper_all(); translate([-200, hood_seam_y - 0.3, -100]) cube([400, 0.6, 300]); }
// the frame round the display
module screen_bezel() P(c_chrome) on_dash() difference() {
    hull() {
        translate([0, 0, -0.3]) linear_extrude(0.1) rrect([-cyd_window[0] / 2 - 5.5, -cyd_window[1] / 2 - 5.5], [cyd_window[0] / 2 + 5.5, cyd_window[1] / 2 + 5.5], 10);
        translate([0, 0, 1.5]) linear_extrude(0.1) rrect([-cyd_window[0] / 2 - 3, -cyd_window[1] / 2 - 3], [cyd_window[0] / 2 + 3, cyd_window[1] / 2 + 3], 7.5);
    }
    translate([0, 0, -2]) linear_extrude(6) rrect([-cyd_window[0] / 2, -cyd_window[1] / 2], [cyd_window[0] / 2, cyd_window[1] / 2], 5);
}
// the beltline trim: a bead on the body's widest contour, all the way round
module belt_trim() P(c_chrome) difference() {
    intersection() { pebble(-0.8); belt_band(1.3); rear_cut(0.8); }
    pebble(0.01);
}

// ------------------------------------------------------------------------------------------- chassis
function pan_x() = m14_body / 2 + bay_clr + wall + 0.2;      // half width of the opening under a motor
function pan_y0() = motor_y - pan_x();
function pan_y1() = motor_y + m14_body / 2 + bay_clr;        // its rear edge: the motor's rear face (no wall there)
module pan_opening(s, grow = 0) translate([s * knob_x, 0, belly_z - 1]) linear_extrude(wall + 2)
    rrect([-pan_x() - grow, pan_y0() - grow], [pan_x() + grow, pan_y1() + grow], 3);
module hatch_shape(grow = 0) rrect([-hatch_half_w - grow, hatch_y[0] - grow], [hatch_half_w + grow, hatch_y[1] + grow], 7);
// the recess the stowed kickstand lies in, flush with the underside: two arms, the foot bar, and room for a
// fingertip in front of the bar. With `grow` it is the box that closes the recess toward the inside.
function stand_foot_y() = hinge_y - stand_len;
module stand_channel(grow = 0) translate([0, 0, belly_z - 1]) linear_extrude(1 + stand_sec[1] + 0.3 + grow) {
    for (s = [-1, 1]) translate([s * stand_arm_x - stand_sec[0] / 2 - 0.4 - grow, stand_foot_y() - 5.4 - grow])
        square([stand_sec[0] + 0.8 + 2 * grow, stand_len + 5.4 + 8.5]);
    translate([-stand_arm_x - stand_sec[0] / 2 - 0.4 - grow, stand_foot_y() - 5.4 - grow]) square([2 * stand_arm_x + stand_sec[0] + 0.8 + 2 * grow, 10.8 + 2 * grow]);
    translate([-11 - grow, stand_foot_y() - 14 - grow]) square([22 + 2 * grow, 14]);
}
// the side coves: a recess on each side under the beltline, running forward parallel to it, with a flat
// floor and its own walls. Left: the power button and, immediately in front of it, the USB socket; right:
// the barrel jack. cove_pt(a): the point of the centre line a forward of the rear centre, in (Y, Z)
function cove_pt(a) = [cove_c[0] - a * cos(dash_angle), cove_c[1] - a * sin(dash_angle)];
module cove_2d(grow = 0) hull() for (a = [0, cove_len]) translate(cove_pt(a)) circle(r = cove_r + grow, $fn = 64);
module cove_cut(s) translate([s * (body_half_w - cove_floor_in + 20), 0, 0]) yz(40) cove_2d();
module cove_back(s) intersection() { translate([s * (body_half_w - (cove_floor_in + wall) / 2), 0, 0]) yz(cove_floor_in + wall) cove_2d(wall); pebble(0); below_belt(); }
// the frame of a point of a cove's floor: local z out of the side, local y = Y, local x = Z on the left side
module cove_at(s, a = 0) translate([s * (body_half_w - cove_floor_in), cove_pt(a)[0], cove_pt(a)[1]]) rotate([0, s * 90, 0]) children();
// the USB socket's opening, in the left cove's frame: its long side across the cove
module usb_2d(grow = 0) rotate(90 - dash_angle) rrect([-usb_panel[1] / 2 - grow, -usb_panel[0] / 2 - grow], [usb_panel[1] / 2 + grow, usb_panel[0] / 2 + grow], 1.8 + grow);
// the card's recess: a short tunnel from the chin to the board's front edge, closed round, with a slot for
// the card in its end wall. The 2D shape lies across the tunnel: x = X, y = out of the dash plane.
module sd_shape(grow = 0) hull() for (x = [-1, 1]) translate([x * (sd_mouth[0] - sd_mouth[1]) / 2, 0]) circle(d = sd_mouth[1] + 2 * grow, $fn = 48);
module sd_frame() on_dash() translate([0, -cyd_pcb_w / 2 - 0.5, -sd_mouth_drop]) rotate([90, 0, 0]) children();
function sd_slot_y() = sd_mouth_drop - cyd_recess - cyd_lcd_h - cyd_pcb_t;      // the board's underside, in the tunnel's frame
module sd_slot() translate([cyd_sd_x0 - 0.6, sd_slot_y() - cyd_sd_h - 0.5]) square([cyd_sd_x1 - cyd_sd_x0 + 1.2, cyd_sd_h + 0.5]);
module sd_tunnel() intersection() {
    sd_frame() { linear_extrude(60) difference() { sd_shape(sd_wall); sd_shape(0); } linear_extrude(0.8) sd_shape(sd_wall); }
    pebble(0); below_belt();
}
module sd_mouth_cut() sd_frame() { translate([0, 0, 0.8]) linear_extrude(60) sd_shape(0); translate([0, 0, -1]) linear_extrude(3) intersection() { sd_slot(); sd_shape(0); } }
module tongue() translate([0, 0, -plate_t]) linear_extrude(plate_t) rrect([-95, 20], [95, tongue_y], 14);
module nest_ribs() {
    y0 = ridge_in + ridge_w + nest_rib_clr;
    x1 = toy_side - ridge_in - ridge_w - nest_rib_clr;
    // two ribs take the ridge's front run between them: the stop toward the user and away from the user
    translate([-100, y0, -0.01]) cube([200, nest_rib_w, nest_rib_h]);
    translate([-100, ridge_in - nest_rib_clr - nest_rib_w, -0.01]) cube([200, nest_rib_w, nest_rib_h]);
    // two ribs inside the ridge's side runs: the stops to the left and to the right
    for (s = [-1, 1]) translate([s * (x1 - nest_rib_w / 2) - nest_rib_w / 2, y0, -0.01]) cube([nest_rib_w, 36, nest_rib_h]);
}
heel_foot = [84, 68];      // [D] the two feet under the plate's tongue: the toy's weight goes straight down through them
module chassis() P(c_lower) difference() {
    union() {
        difference() {
            union() { intersection() { pebble(0); below_belt(); rear_cut(); } tongue(); }
            difference() { cavity(); stand_channel(1.6); }
            toy_pocket();
        }
        nest_ribs();
        for (s = [-1, 1]) cove_back(s);
        sd_tunnel();
        // kickstand hinge lugs and the posts of the heel feet under the plate's tongue
        for (s = [-1, 1], k = [-1, 1]) hull() {
            translate([s * stand_arm_x + k * (stand_sec[0] / 2 + 2.7), hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(r = 3.6, h = 4, center = true, $fn = 32);
            translate([s * stand_arm_x + k * (stand_sec[0] / 2 + 2.7) - 2, hinge_y - 5, -plate_t - 0.1]) cube([4, 10, 0.1]);
        }
        for (s = [-1, 1]) translate([s * heel_foot[0], heel_foot[1], table_z + foot_h]) cylinder(r1 = 5.5, r2 = 7, h = -plate_t - table_z - foot_h + 0.01);
    }
    stand_channel();
    for (s = [-1, 1]) { pan_opening(s); cove_cut(s); }
    cove_at(-1) translate([0, 0, -10]) cylinder(d = switch_hole_d, h = 20);
    cove_at(-1, usb_at) translate([0, 0, -10]) linear_extrude(20) usb_2d(0.2);
    cove_at(1) translate([0, 0, -10]) cylinder(d = jack_thread_d + 0.3, h = 20);
    translate([0, 0, belly_z - 1]) linear_extrude(wall + 2) hatch_shape();
    sd_mouth_cut();
    // slots for the hood's lugs, the bores of the fasteners and the counterbores their heads sit in
    for (s = [-1, 1]) { lug(s, lock_y, lock_lug, 0.4); lug(s, front_lug_y, front_lug, 0.4); }
    lock_bore();
    for (s = [-1, 1]) translate([s * (body_half_w - 1.4), lock_y, lock_z]) rotate([0, s * 90, 0]) cylinder(d = lock_head_d + 0.6, h = 10);
}
module belly_hatch() P(c_lower) translate([0, 0, belly_z]) linear_extrude(wall) hatch_shape(-0.3);
// rubber feet: two under the console's front corners, two under the heel posts
module feet() P(c_dark) {
    for (s = [-1, 1]) translate([s * 95, -60, table_z]) cylinder(r = 6, h = foot_h + 0.01);
    for (s = [-1, 1]) translate([s * heel_foot[0], heel_foot[1], table_z]) cylinder(r = 5.5, h = foot_h);
}
// dome feet on the chin: what the machine stands on when the kickstand is open
function chin_pad() = let(o = [60, plan_bow_cy - sqrt(plan_bow_r * plan_bow_r - 3600)], d = 4.5,
        e = belt(o[1]), z = e - (e - belly_z) * ell(d / roll_bot_nose)) [o[0], o[1] + d, z];
module chin_pads() P(c_dark) for (s = [-1, 1]) translate([s * chin_pad()[0], chin_pad()[1], chin_pad()[2]]) sphere(r = stand_sec[1] / 2, $fn = 32);

// ------------------------------------------------------------------------------------------- gears
// (P is always the outermost call, so that a section cuts every part in the machine's coordinates)
module at_knob(s) translate([s * knob_x, knob_y, 0]) children();
module at_motor(s) translate([s * knob_x, motor_y, 0]) children();
function socket_roof() = z_knob_top + 0.4;
module knob_gear(s) {
    zr = socket_roof();
    P(c_gear) at_knob(s) difference() {
        translate([0, 0, gear_z0]) linear_extrude(gear_w_knob) rotate(90 + 180 / z_knob_v2) gear2d(gear_module, z_knob_v2, gear_pressure, gear_backlash);
        translate([0, 0, gear_z0 - 1]) cylinder(r = hub_r - 0.01, h = gear_w_knob + 2);
    }
    P(c_cap) at_knob(s) difference() {
        union() {
            translate([0, 0, gear_z0]) cylinder(r = hub_r, h = zr + 1.2 - gear_z0);
            translate([0, 0, zr + 1.2]) scale([1, 1, (hub_top_z - zr - 1.2) / hub_r]) difference() { sphere(r = hub_r); translate([0, 0, -hub_r]) cube(2 * hub_r, center = true); }
        }
        translate([0, 0, gear_z0 - 1]) cylinder(d = knob_d + 2 * knob_clr_v2, h = zr - gear_z0 + 1);
        // six slots: the socket's fingers, as on the gears the owner printed
        for (a = [0 : 60 : 300]) rotate(a) translate([knob_d / 2 - 0.5, -0.6, gear_z0 - 1]) cube([hub_r, 1.2, 5.5]);
    }
    // a dot on the cap, so that the turning shows
    P(c_accent) at_knob(s) translate([11, 0, zr + 1.2 + (hub_top_z - zr - 1.2) * sqrt(1 - pow(11 / hub_r, 2)) - 0.9]) sphere(r = 1.9, $fn = 24);
}
module pinion(s) P(c_pinion) at_motor(s) difference() {
    union() {
        translate([0, 0, pinion_z0]) linear_extrude(gear_w_pinion) rotate(-90 + 180 / z_pinion_v2) gear2d(gear_module, z_pinion_v2, gear_pressure, gear_backlash);
        translate([0, 0, motor_face_z + 3]) cylinder(r = 6.5, h = pinion_z0 - motor_face_z - 3 + 0.01);
    }
    translate([0, 0, motor_face_z]) cylinder(d = m14_shaft_d + 0.2, h = 40);
}

// ------------------------------------------------------------------------------------------- motor cartridge
// carrier (plate on the motor's face, three walls down to the pan), the pan that closes the belly, the motor.
// It leaves downward with its pinion; the leads leave through a notch in the wall toward the middle.
module motor_cartridge(s) {
    px = pan_x() - 0.2;
    y0 = pan_y0() - motor_y;      // the cartridge in the motor's frame
    y1 = pan_y1() - motor_y;
    P("#8792a0") at_motor(s) {
        difference() {
            // the plate on the motor's face: round, to stand inside the gear housing
            intersection() {
                translate([0, 0, motor_face_z]) linear_extrude(2.5) rrect([-px, y0 + 0.2], [px, y1 - 0.1], 3);
                cylinder(r = pont_r_pin - wall - 0.4, h = 100);
            }
            translate([0, 0, motor_face_z - 1]) cylinder(d = m14_boss_d + 0.6, h = 5);
            for (a = [-1, 1], b = [-1, 1]) translate([a * m14_hole_pitch / 2, b * m14_hole_pitch / 2, motor_face_z - 1]) cylinder(d = 3.3, h = 5);
        }
        // three walls from the pan up to the plate; their corners stop under the dash
        difference() {
            intersection() {
                difference() {
                    translate([0, 0, belly_z + pan_t - 0.01]) linear_extrude(motor_face_z - belly_z - pan_t + 0.02) rrect([-px, y0 + 0.2], [px, y1 - 0.1], 3);
                    translate([0, 0, belly_z]) linear_extrude(motor_face_z - belly_z + 1) translate([-px + wall, y0 + 0.2 + wall]) square([2 * (px - wall), 100]);
                }
                union() { cylinder(r = pont_r_pin - wall - 0.4, h = 100); translate([-50, -100, belly_z]) cube([100, 200, pin_pocket_z0 - 1 - belly_z]); }
            }
            translate([-s * (px - wall / 2), 0, belly_z + pan_t + 5]) cube([wall + 2, 12, 10], center = true);
        }
        translate([0, 0, belly_z]) linear_extrude(pan_t) rrect([-pan_x() + 0.3, y0 + 0.3], [pan_x() - 0.3, y1 - 0.3], 2.7);
    }
    P(c_motor) at_motor(s) translate([-m14_body / 2, -m14_body / 2, motor_bot_z]) cube([m14_body, m14_body, m14_len]);
    P(c_steel) at_motor(s) {
        translate([0, 0, motor_face_z]) cylinder(d = m14_boss_d, h = m14_boss_h);
        translate([0, 0, motor_face_z]) cylinder(d = m14_shaft_d, h = m14_shaft_len);
        for (a = [-1, 1], b = [-1, 1]) translate([a * m14_hole_pitch / 2, b * m14_hole_pitch / 2, motor_face_z + 2.5]) cylinder(d = 5.5, h = 2);
        // the pan's screws
        for (a = [-1, 1], y = [y0 + 5, y1 - 6]) translate([a * (pan_x() - 4.5), y, belly_z - 0.4]) cylinder(d = 5.5, h = 0.6);
    }
}

// ------------------------------------------------------------------------------------------- kickstand
// angle 0: stowed in its recess, flush with the underside; stand_open: open. Behind the hinge each arm has a
// heel whose slanted face lies against the bottom plate's underside when the stand is open: the hard stop.
function heel_c() = -plate_t - hinge_z - stand_stop_clr;       // the heel's face from the hinge axis
function heel_y(z) = (heel_c() - z * cos(stand_open)) / sin(stand_open);
module kickstand(angle = 0) translate([0, hinge_y, hinge_z]) rotate([angle, 0, 0]) translate([0, -hinge_y, -hinge_z]) P(c_chrome) {
    t = stand_sec[1];
    for (s = [-1, 1]) {
        hull() {
            translate([s * stand_arm_x, hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(d = t, h = stand_sec[0], center = true, $fn = 32);
            translate([s * stand_arm_x, stand_foot_y(), hinge_z]) scale([stand_sec[0] / t, stand_sec[0] / t, 1]) sphere(d = t, $fn = 32);
        }
        translate([s * stand_arm_x, hinge_y, hinge_z]) yz(stand_sec[0]) polygon([[0, -t / 2], [heel_y(-t / 2), -t / 2], [heel_y(t / 2), t / 2], [0, t / 2]]);
    }
    hull() for (s = [-1, 1]) translate([s * stand_arm_x, stand_foot_y(), hinge_z]) scale([stand_sec[0] / t, stand_sec[0] / t, 1]) sphere(d = t, $fn = 32);
}
module hinge_pins() P(c_steel) for (s = [-1, 1]) translate([s * stand_arm_x, hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(d = 3, h = stand_sec[0] + 12, center = true, $fn = 20);

// ------------------------------------------------------------------------------------------- side panels
// left (s = -1): the power button and the USB panel socket; right (s = 1): the barrel jack. Each on the flat
// floor of its cove, with its body behind the wall.
module side_panel(s) {
    if (s < 0) {
        P(c_chrome) cove_at(-1) difference() { rdisc((switch_nut_d - 1) / 2, 0.01, 2.2, 1.0); translate([0, 0, 1.2]) cylinder(r = 4.9, h = 2); }
        P(c_accent) cove_at(-1) rdisc(4.6, 1.2, 2.2 + button_out, 1.6);
        P(c_dark) cove_at(-1) translate([0, 0, -switch_body_depth]) cylinder(d = switch_hole_d - 0.5, h = switch_body_depth);
        P(c_chrome) cove_at(-1, usb_at) translate([0, 0, 0.01]) linear_extrude(0.9) difference() { usb_2d(1.2); usb_2d(0); }
        P(c_dark) cove_at(-1, usb_at) {
            translate([0, 0, -wall - 0.5]) linear_extrude(wall + 0.9) usb_2d(0);
            translate([0, 0, -wall - 0.05 - usb_socket[2]]) linear_extrude(usb_socket[2]) rotate(90 - dash_angle) square([usb_socket[0], usb_socket[1]], center = true);
        }
        P("#e8e8e8") cove_at(-1, usb_at) translate([0, 0, 0.4]) linear_extrude(0.1) rotate(90 - dash_angle) square([1.2, 7.2], center = true);
    } else {
        P(c_chrome) cove_at(1) translate([0, 0, 0.01]) cylinder(d = jack_nut_af / cos(30), h = 2.4, $fn = 6);
        P(c_dark) cove_at(1) { translate([0, 0, 2.3]) cylinder(d = 7.5, h = 0.4); translate([0, 0, -jack_body_len]) cylinder(d = jack_thread_d - 0.5, h = jack_body_len); }
    }
}

// ------------------------------------------------------------------------------------------- reference objects
// the display board in its place under the dash, its connectors and what is plugged into them
function usb_plug_y0() = cyd_usb_offset - usb_plug[1] + cyd_usb_w / 2 + 1;
function usb_plug_z0() = -cyd_recess - cyd_lcd_h - cyd_pcb_t - cyd_usb_h - 2.2;
module cyd_board() on_dash() {
    zp = -cyd_recess - cyd_lcd_h;                 // top of the PCB
    P(c_pcb) translate([-cyd_pcb_l / 2, -cyd_pcb_w / 2, zp - cyd_pcb_t]) cube([cyd_pcb_l, cyd_pcb_w, cyd_pcb_t]);
    P("#30343a") translate([-cyd_lcd_l / 2, -cyd_lcd_w / 2, zp]) cube([cyd_lcd_l, cyd_lcd_w, cyd_lcd_h - 0.1]);
    P("#3d4148") translate([-30, -18, zp - cyd_pcb_t - cyd_back_h]) cube([60, 36, cyd_back_h]);
    P(c_usb) translate([cyd_pcb_l / 2 - 5.5 + 0.6, cyd_usb_offset - cyd_usb_w / 2, zp - cyd_pcb_t - cyd_usb_h]) cube([5.5, cyd_usb_w, cyd_usb_h]);
    P(c_sd) translate([cyd_sd_x0, -cyd_pcb_w / 2, zp - cyd_pcb_t - cyd_sd_h]) cube([cyd_sd_x1 - cyd_sd_x0, 15, cyd_sd_h]);
    P("#e9e9e9") translate([cyd_sd_x0 + 2, -cyd_pcb_w / 2 - sd_card_out, zp - cyd_pcb_t - cyd_sd_h + 0.4]) cube([11, 15, 0.8]);   // the card
    P(c_dark) translate([cyd_pcb_l / 2 + 0.6, usb_plug_y0(), usb_plug_z0()]) cube(usb_plug);                                        // the right-angle plug
}
// what the screen shows (a stand-in for the Picture screen), lying on the LCD
module screen_image() on_dash() translate([0, 0, -cyd_recess - 0.1]) {
    w = cyd_window[0] - 1; h = cyd_window[1] - 1;
    P(c_screen) linear_extrude(0.1) rrect([-w / 2, -h / 2], [w / 2, h / 2], 2);
    P("#f6c445") translate([0, 0, 0.1]) linear_extrude(0.06) translate([0, h / 2 - 6]) text("Sketch-O-Tron", size = 4.4, font = "Racing Sans One", halign = "center", valign = "center");
    for (i = [0 : 2]) {
        P(["#2f80ed", "#27ae60", "#eb5757"][i]) translate([0, 0, 0.1]) linear_extrude(0.06) rrect([-w / 2 + 3 + i * (w - 6) / 3 + 1, -h / 2 + 4], [-w / 2 + 3 + (i + 1) * (w - 6) / 3 - 1, h / 2 - 13], 2.5);
        P("white") translate([0, 0, 0.16]) linear_extrude(0.05) translate([-w / 2 + 3 + (i + 0.5) * (w - 6) / 3, -h / 2 + 8.5]) text(["Lines", "Pattern", "Hatch"][i], size = 2.6, halign = "center", valign = "center");
    }
}
// electronics on the belly hatch (typical module sizes: A-11). mod_at: a corner of the layout, [X, Y]
mod_at = [-47, -42];      // [D]
function mod_z() = belly_z + wall + 3;            // on 3 mm standoffs
module at_mod() translate([mod_at[0], mod_at[1], mod_z()]) children();
module modules_ref() {
    P("#2b5fa8") at_mod() cube([mod_lm2596[0], mod_lm2596[1], 1.6]);                                  // LM2596: 12 V to 5 V
    P("#1c1c1c") at_mod() translate([22, 3, 1.6]) cube([12, 12, mod_lm2596[2] - 4]);
    P("#b9bec4") at_mod() translate([4, 5, 1.6]) cylinder(d = 8, h = mod_lm2596[2] - 3.5);
    P("#2f6b3a") at_mod() translate([2, 23, 0]) cube([40, 9, 9]);                                     // terminal strip and fuse
    P("#6a3d9a") at_mod() translate([48, 1, 0]) cube([mod_mcp[0], mod_mcp[1], 1.6]);                  // MCP23017
    P("#1c1c1c") at_mod() translate([52, 5, 1.6]) cube([18, 8, 3]);
    P("#b02a2a") at_mod() for (y = [0, 16.5]) translate([79, y, 0]) cube([mod_a4988[0], mod_a4988[1], 1.6]);      // two A4988
    P("#c9ccd1") at_mod() for (y = [0, 16.5]) translate([84, y + 3, 3]) cube([9, 9, mod_a4988[2] - 5]);
}
// cables. USB: from the right-angle plug at the display board's right end, down behind the card's recess,
// across on the box of the kickstand's recess (held by clips) to the socket in the left cove. 12 V: from the
// jack in the right cove across the same way to the button in the left cove, and back to the terminal strip.
// The motors' leads and the bus to the display board.
module cables_ref() {
    zm = mod_z() + 2.5;
    zb = belly_z + stand_sec[1] + 0.3 + 1.6;       // top of the box of the kickstand's recess: the cables lie on it
    pz = usb_plug_z0() + usb_plug[2] / 2;
    px = cyd_pcb_l / 2 + 0.6 + usb_plug[0] / 2;
    fx = body_half_w - cove_floor_in;              // the coves' floors
    u = cove_pt(usb_at);
    P("#16181b") tube([dash_pt([px, usb_plug_y0() + 1, pz]), dash_pt([px, usb_plug_y0() - 6, pz - 3]), [40, -55, zb + 2.2], [-50, -55, zb + 2.2], [-82, -58, 2],
        [-(fx - wall - usb_socket[2] - 4), u[0], u[1]], [-(fx - wall - usb_socket[2]), u[0], u[1]]], usb_cable_d);
    P(c_lower) for (x = [-36, 30]) translate([x - 3, -58.5, zb + 0.01]) difference() { cube([6, 7, 5.2]); translate([-1, 3.5, 2.3]) rotate([0, 90, 0]) cylinder(d = usb_cable_d + 0.4, h = 8, $fn = 20); translate([-1, 2.6, 3]) cube([8, 1.8, 4]); }
    jr = [fx - jack_body_len, cove_c[0], cove_c[1]];
    br = [-(fx - switch_body_depth), cove_c[0], cove_c[1]];
    P("#c0392b") tube([jr + [0, 1.2, 0], [74, -49.5, 3], [50, -48.5, zb + 1.4], [-50, -48.5, zb + 1.4], [-74, -50, 3], br + [0, -1.5, 0]], 2.2);
    P("#c0392b") tube([br + [0, 1.5, 0], [-72, -45.5, 4], [-61, -30, 2], [-52, -16, 3], [mod_at[0] + 4, mod_at[1] + 27, zm + 6]], 2.2);
    P("#1c1c1c") tube([jr + [0, -1.2, 0], [74, -47, 3], [50, -46, zb + 1.4], [-40, -46, zb + 1.4], [-51, -40, 1], [-51, -20, 2], [mod_at[0] + 4, mod_at[1] + 30, zm + 6]], 2.2);
    // the motors' leads: out of the cartridges toward the middle, over the kickstand's recess, to the drivers
    mx = knob_x - pan_x() - 1;
    P("#7f8790") tube([[mx, motor_y, -3], [mx - 6, motor_y + 2, 2], [mod_at[0] + 79 + mod_a4988[0] + 1, mod_at[1] + 22, zm + 3.5]], 3);
    P("#7f8790") tube([[-mx, motor_y, -3], [-mx + 6, motor_y + 8, 3], [-58, -6.5, 4], [44, -6.5, 4], [mod_at[0] + 79 + mod_a4988[0] + 1, mod_at[1] + 8, zm + 3.5]], 3);
    // the bus and 5 V from the modules up to the display board's connectors
    P("#d9d2c0") tube([[mod_at[0] + 60, mod_at[1] + 10, zm + 1], [mod_at[0] + 60, mod_at[1] + 12, zm + 10], dash_pt([10, 4, -cyd_recess - cyd_lcd_h - cyd_pcb_t - cyd_back_h - 2])], 2.6);
}
// the toy with its knobs, its window and a drawing on it
function _rose(n) = [for (i = [0 : n]) let(a = i * 360 * 7 / n, r = 30 + 16 * cos(a * 8 / 7)) [r * 1.25 * cos(a), r * sin(a)]];
module toy() {
    P(c_toy) {
        difference() {
            translate([0, 0, ridge_h]) linear_extrude(toy_t - ridge_h) rrect([-toy_side, 0], [toy_side, toy_d], toy_corner_r);
            translate([-window_x0, window_y0, z_face - 0.8]) cube([2 * window_x0, window_h, 2]);
        }
        linear_extrude(ridge_h + 0.01) difference() {
            rrect([-toy_side + ridge_in, ridge_in], [toy_side - ridge_in, toy_d - ridge_in], 1);
            rrect([-toy_side + ridge_in + ridge_w, ridge_in + ridge_w], [toy_side - ridge_in - ridge_w, toy_d - ridge_in - ridge_w], 1);
        }
    }
    P("#b9bdc1") translate([-window_x0, window_y0, z_face - 0.8]) cube([2 * window_x0, window_h, 0.3]);
    P("#3b4046") translate([0, window_y0 + window_h / 2, z_face - 0.5]) linear_extrude(0.12) {
        pts = _rose(700);
        for (i = [0 : len(pts) - 2]) hull() { translate(pts[i]) circle(d = 0.7, $fn = 6); translate(pts[i + 1]) circle(d = 0.7, $fn = 6); }
        hull() { translate([-window_x0 + 6, -window_h / 2 + 6]) circle(d = 0.7, $fn = 6); translate([-window_x0 + 6, 0]) circle(d = 0.7, $fn = 6); }
        hull() { translate([-window_x0 + 6, 0]) circle(d = 0.7, $fn = 6); translate(pts[350]) circle(d = 0.7, $fn = 6); }
    }
    P("#f4f4f2") for (s = [-1, 1]) translate([s * knob_x, knob_y, z_face]) cylinder(d = knob_d, h = knob_h);
}
