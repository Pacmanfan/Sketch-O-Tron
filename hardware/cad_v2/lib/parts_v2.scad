// Sketch-O-Tron V2 — the parts of the concept model (SOT-MECH-011). The print set (assembly_v2.scad, PRINT;
// build_v2.py print) is made from these modules, with the fastenings and print features of REQ-CHAT-20261208-003.
// The model rests on assumed values ([A] in config_v2.scad, documentation/assumptions_v2.md) until the gauges
// (lib/gauges_v2.scad) have checked them on the real toy and motor.
//
// Each module draws one part in place, in the toy's coordinates (X = 0 centre line, Y = 0 the toy's front
// edge, Z = 0 its lowest point). Printed parts are cut out of the one body surface of lib/skin_v2.scad:
//   chassis()      lower body: console tub with the two motor pods under it, the wall the toy stands against,
//                  bottom plate with its locating ribs, side walls, the plate's tongue under the toy with the
//                  sill that carries the kickstand (cheeks, centre knuckle, stop rib), the card's recess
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

cut = "none";        // [D] "none", or a section: "knob" (through the right knob's axis), "mid" (through the centre line) or "stand" (through the kickstand, beside its centre knuckle)
cut_slab = 45;       // [D] a section keeps this much behind its plane, so that what lies further away does not show through

// what a section removes: everything in front of its plane (X greater) and everything beyond the slab
module cutter() {
    x = cut == "knob" ? knob_x : cut == "stand" ? 30 : 0;
    slab = cut == "stand" ? 22 : cut_slab;
    translate([x, -300, -200]) cube([400, 700, 500]);
    translate([x - slab - 400, -300, -200]) cube([400, 700, 500]);
}
// a part in its colour; with a section active the cut face keeps that colour.
// $only: "" draws every body. Set to a colour (for one call: kickstand(0, $only = c_stand)) it draws only the
// bodies of that colour, which is how assembly_v2.scad's scene "part" takes one material out of a module that
// holds several (a printed carrier, the motor in it, its screws).
$only = "";
module P(col) {
    if ($only == "" || $only == col)
        color(col) if (cut == "none") children(); else difference() { union() children(); cutter(); }
}

// ------------------------------------------------------------------------------------------- helpers
// a disc with a rounded top edge
module rdisc(r, z0, z1, er) rotate_extrude() hull() {
    translate([0, z0]) square([r, 0.01]);
    translate([0, z1 - 0.01]) square([max(r - er, 0.01), 0.01]);
    translate([r - er, z1 - er]) circle(r = er);
}
// a post with a rounded BOTTOM edge
module rpost(r, z0, z1, er) rotate_extrude() intersection() {
    hull() {
        translate([0, z1 - 0.01]) square([r, 0.01]);
        translate([0, z0]) square([max(r - er, 0.01), 0.01]);
        translate([r - er, z0 + er]) circle(r = er);
    }
    translate([0, z0 - 1]) square([r + 1, z1 - z0 + 2]);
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
// V1's involute outline (util.scad, frozen). Where its root circle lies outside the base circle (the 49 tooth
// knob gear) the teeth's root corners fall on that circle's facets and leave no clean solid; a root circle
// 0.05 mm larger, finely faceted, covers them (the root is 0.05 mm higher, the clearance 0.20 mm instead of 0.25)
module gear2d_v2(m, z) union() { gear2d(m, z, gear_pressure, gear_backlash); circle(r = m * z / 2 - 1.25 * m + 0.05, $fn = 360); }
// a hole whose axis lies level when printed: round, with a 45 degree point toward `up` (2D, degrees) so that
// its top prints without support
module teardrop_2d(d, up = 90) hull() { circle(d = d); rotate(up) polygon([[0, -d / 2 * 0.7071], [d / 2 * 1.4142, 0], [0, d / 2 * 0.7071]]); }
// children drawn along +Z, turned so that +Z points along the unit vector v and moved to p
module along(p, v) translate(p) rotate([0, acos(v[2]), atan2(v[1], v[0])]) children();
// the hole of an M3 countersunk (flat head) screw entering from z = 0 upward: head cone and shank
module m3_countersunk(len = 20) { translate([0, 0, -0.01]) cylinder(d1 = 6.4, d2 = m3_clear_d, h = 1.5, $fn = 32); cylinder(d = m3_clear_d, h = len, $fn = 24); }
// a ball whose upper half ends in a 45 degree cone: hulled, it rounds the edges of a panel that is printed
// upside down without the round's upper part overhanging the bed
module bevel_ball(d) rotate_extrude($fn = 40) polygon(concat([[0, -d / 2]],
    [for (a = [-90 : 7.5 : 45]) [d / 2 * cos(a), d / 2 * sin(a)]], [[d / 2 * 0.4142, d / 2], [0, d / 2]]));

// ------------------------------------------------------------------------------------------- body solids
// the hood and the side walls stop in front of the drawing window; rounded corners in plan
module rear_cut(grow = 0) translate([0, 0, -100]) linear_extrude(250)
    rrect([-body_half_w - 0.01 - grow, -250], [body_half_w + 0.01 + grow, collar_rear_y + grow], collar_corner_r + grow);

// gear housing over one gear pair: round the knob gear, round the pinion and the motor's top, running out
// to a point on the dash
pin_pocket_z0 = pinion_z0 - 8;         // [C] the housing's pocket reaches down through the dash's roof into the console, where the pinion's hub comes up from the motor
module pontoon(s) hull() {
    translate([s * knob_x, knob_y, 0]) rdisc(pont_r_knob, belt_z, pont_z, pont_edge_r);
    translate([s * knob_x, motor_y, 0]) rdisc(pont_r_pin, pin_pocket_z0, pont_z, pont_edge_r);
    translate([s * knob_x, dash_y0 + 9, dash_z(dash_y0 + 9) - 1.5]) sphere(r = 6);
}
module upper_all() {
    intersection() { pebble(0); above_belt(); rear_cut(); }
    for (s = [-1, 1]) intersection() { pontoon(s); above_belt(); }
}
// the console's inside: in front of the wall the toy stands against
module cavity() intersection() { pebble(wall); translate([-200, -300, -100]) cube([400, 300 - toy_gap - rear_wall, 300]); }
// the space the toy takes, with its clearances, open to the rear and upward to the hood's underside
module toy_pocket() translate([-toy_side - nest_clr_side, -toy_gap, 0]) cube([toy_w + 2 * nest_clr_side, 400, hood_under_z]);
// the gears' rooms in the dash and the hood: round the knob gear, round the pinion, and the hole the hubcap
// shows through
module gear_pockets() for (s = [-1, 1]) {
    translate([s * knob_x, knob_y, belt_z - 0.01]) cylinder(r = pont_r_knob - skin, h = pont_z - skin - belt_z);
    translate([s * knob_x, motor_y, pin_pocket_z0]) cylinder(r = pont_r_pin - wall, h = pont_z - wall - pin_pocket_z0);
    translate([s * knob_x, knob_y, 0]) cylinder(r = hub_r + 0.8, h = 100);
}

// ------------------------------------------------------------------------------------------- hood
// Lifts straight off. Two lugs at the rear drop into the side walls and are held by the two thumb screws,
// in line with the felt strip; two lugs at the front only locate it; its front edge lies on a ledge of the
// dash.
function lug_x() = toy_side + nest_clr_side + 2.4;      // inner face of the lugs in the side walls
module lug(s, y, d, grow = 0) translate([s * (lug_x() + d[0] / 2), y, belt_z - d[2] / 2 - grow / 2 + 0.5])
    cube([d[0] + 2 * grow, d[1] + 2.5 * grow, d[2] + 1 + grow], center = true);
// the hood is a shell between its front beam and the beam that carries the felt
module hood_hollow() intersection() {
    pebble(wall);
    translate([-hood_felt[0] / 2, hood_beam_y, hood_under_z - 0.01]) cube([hood_felt[0], hood_felt_y - 1.5 - hood_beam_y, 100]);
}
// the thumb screw's clearance through the side wall and the lug (inboard to the toy's side wall)
module lock_bore() for (s = [-1, 1]) translate([s * (lug_x() - 1), lock_y, lock_z]) rotate([0, s * 90, 0]) cylinder(d = m3_clear_d, h = 30, $fn = 24);
// the short heat-set insert in each rear lug, pressed in from the lug's outer face
module lock_insert() for (s = [-1, 1]) translate([s * (lug_x() + lock_lug[0] + 0.01), lock_y, lock_z]) rotate([0, -s * 90, 0]) cylinder(d = insert_hole_d, h = cyd_insert_len + 0.2, $fn = 24);
module hood() P(c_upper) difference() {
    union() {
        difference() {
            intersection() { upper_all(); translate([-200, hood_seam_y + 0.2, -100]) cube([400, 400, 300]); }
            toy_pocket(); cavity(); gear_pockets(); hood_hollow();
        }
        for (s = [-1, 1]) { lug(s, lock_y, lock_lug); lug(s, front_lug_y, front_lug); }
    }
    lock_bore();
    lock_insert();
    badge_seat();
    belt_trim_seat();
}
// the felt strip under the hood: the only thing that presses on the toy's face
module hood_felt_strips() P(c_felt) translate([-hood_felt[0] / 2, hood_felt_y, z_face]) cube([hood_felt[0], hood_felt[1], hood_gap]);
// the chrome ring round each hubcap: a half-round bead with a flat underside, glued onto the housing's top
module bezel_ring() rotate_extrude() intersection() { translate([hub_r + 0.8 + 2.6, 0]) scale([1, 0.62]) circle(r = 2.6, $fn = 32); translate([0, 0]) square([60, 10]); }
module bezel_rings() P(c_chrome) for (s = [-1, 1]) translate([s * knob_x, knob_y, pont_z]) bezel_ring();
// the name, on the hood between the knobs. Printed in silver as one flat piece: the letters stand on a backing
// that follows their outline (so that each line is one piece), which sits in a seat in the hood
module badge_text_2d() {
    translate([0.26, 16.5]) text("Sketch-O-Tron", size = 10.634, font = "Racing Sans One", halign = "center", $fs = 0.2, $fa = 4);
    translate([0.06, 16.5 - 9.16]) text("3000", size = 8.754, font = "Racing Sans One", halign = "center", $fs = 0.2, $fa = 4);
}
module badge_back_2d(grow = 0) offset(r = 1.4 + grow, $fn = 24) badge_text_2d();
// (grown by a hair, so that letters that touch at a point join)
module badge_shape() { linear_extrude(0.8) badge_back_2d(); translate([0, 0, 0.8 - 0.01]) linear_extrude(0.81) offset(delta = 0.02) badge_text_2d(); }
module badge() P(c_chrome) translate([0, 0, crest_z - trim_seat]) badge_shape();
module badge_seat() translate([0, 0, crest_z - trim_seat]) linear_extrude(5) badge_back_2d(0.15);
// The hood's two thumb screws (the owner, 2026-12-09: printed): a printed knob, silver, on an M3 x 8 cap screw.
// The screw's head is pressed into the knob from above (with the soldering iron and the insert tip, as an
// insert, or glued); the head bears on the knob's floor, so that tightening pulls on the knob, not on the
// press fit. The knob stands in a counterbore in the side wall; the screw goes through the wall into the
// short insert in the hood's rear lug. Drawn with the knob's underside at z = 0, its axis along Z.
knob_floor = 1.6;            // [C] the knob's floor under the screw's head
knob_head  = [5.3, 3.0];     // [C] the head's pocket: 0.2 under an M3 cap head's 5.5, so that it is pressed in; its depth
function lock_floor() = body_half_w - lock_sink;             // the counterbore's floor, right side
// ten lobes for the fingers, a round outline without an edge
module lock_knob_2d() polygon([for (a = [0 : 2 : 358]) let(r = lock_knob[0] / 2 - 0.45 + 0.45 * cos(10 * a)) [r * cos(a), r * sin(a)]]);
module lock_knob() difference() {
    intersection() {
        linear_extrude(lock_knob[1]) lock_knob_2d();
        // a 2 mm round over the top, a 45 degree chamfer at the bed (0.6 on the lobes). The profile is 0.3
        // wider than the lobes, so that no face of it lies on theirs, and its 4 degree facets (from 1) fall
        // between the outline's points (every 2 degrees): faces or edges on each other leave no clean solid
        let(r = lock_knob[0] / 2 + 0.3) rotate(1) rotate_extrude($fn = 90) hull() {
            square([r - 0.9, 0.01]);
            translate([0, 0.9]) square([r, 0.01]);
            translate([r - 2, lock_knob[1] - 2]) circle(r = 2, $fn = 32);
            translate([0, lock_knob[1] - 0.01]) square([0.01, 0.01]);
        }
    }
    translate([0, 0, -1]) cylinder(d = m3_clear_d, h = 10, $fn = 24);
    translate([0, 0, knob_floor]) cylinder(d = knob_head[0], h = 10, $fn = 40);
    // the pocket's rim chamfered: no sharp edge on top
    translate([0, 0, lock_knob[1] - 0.6]) cylinder(d1 = knob_head[0], d2 = knob_head[0] + 1.4, h = 0.61, $fn = 40);
}
module hood_locks() for (s = [-1, 1]) translate([s * lock_floor(), lock_y, lock_z]) rotate([0, s * 90, 0]) {
    P(c_chrome) lock_knob();
    P(c_steel) {
        translate([0, 0, knob_floor]) cylinder(d = 5.0, h = knob_head[1], $fn = 24);
        translate([0, 0, knob_floor - 8]) cylinder(d = 2.9, h = 8, $fn = 16);
    }
}

// ------------------------------------------------------------------------------------------- dash
module cyd_opening() on_dash() {
    translate([0, 0, -6]) linear_extrude(20) rrect([-cyd_window[0] / 2, -cyd_window[1] / 2], [cyd_window[0] / 2, cyd_window[1] / 2], 5);
    translate([-cyd_lcd_l / 2 - 0.4, -cyd_lcd_w / 2 - 0.4, -30]) cube([cyd_lcd_l + 0.8, cyd_lcd_w + 0.8, 30 - cyd_recess]);
}
// the ledge the hood's front edge lies on: it closes the seam from below. It also carries the dash's two
// screws into the posts on the console floor (countersunk; under the hood, so they are hidden), each on a pad
function ledge_top() = top_raw(0, hood_seam_y) - wall - 0.25;
function dash_post_top() = ledge_top() - 3 - 0.2;            // the posts stop 0.2 under the ledge
module hood_ledge() {
    translate([-dash_screw_x - 6, hood_seam_y - 6, ledge_top() - 2]) cube([2 * dash_screw_x + 12, 9.5, 2]);
    for (s = [-1, 1]) translate([s * dash_screw_x, dash_screw_y, ledge_top() - 3]) cylinder(d = 10, h = 1.01, $fn = 40);
}
module dash_screws() for (s = [-1, 1]) translate([s * dash_screw_x, dash_screw_y, ledge_top() + 0.01]) rotate([180, 0, 0]) m3_countersunk(10);
// the display board's four posts: short M3 inserts, the board screwed on from below (M3 x 4: a longer screw
// would reach the end of the insert's hole). They end 0.05 short of the board: the screws pull the panel
// against its pocket, and the posts stop the board. The panel's pocket trims their inner sides.
function cyd_post_z0() = -cyd_recess - cyd_lcd_h + 0.05;
module cyd_posts() on_dash() for (a = [-1, 1], b = [-1, 1]) translate([a * cyd_hole_dx / 2, b * cyd_hole_dy / 2, cyd_post_z0()]) cylinder(d = insert_hole_d + 2 * insert_wall, h = cyd_recess + cyd_lcd_h - 0.65, $fn = 40);
module cyd_inserts() on_dash() for (a = [-1, 1], b = [-1, 1]) translate([a * cyd_hole_dx / 2, b * cyd_hole_dy / 2, cyd_post_z0() - 0.01]) cylinder(d = insert_hole_d, h = cyd_insert_len + 0.1, $fn = 24);
// the seat of the screen's frame
module bezel_seat() on_dash() translate([0, 0, -trim_seat]) linear_extrude(5) offset(r = 0.15) screen_bezel_outline();
// the nose: a magnet in a pad on each side, in the dash above the seam and in the chassis below it
function nose_wall_y(x) = plan_bow_cy - sqrt(plan_bow_r * plan_bow_r - x * x) + wall;    // the front wall's inside, at the seam
// The seam climbs about 14 degrees here: the lower pad's top follows it (a slab 4 mm deep under the seam), and the
// magnets lie square to it (nose_magnet_n()), so that both pockets have their full depth.
module nose_pad(s, upper) let(y = nose_wall_y(nose_magnet_x), z = belt(y))
    intersection() {
        pebble(0.01);
        // (each reaches 1 mm across the seam; the seam's cut trims it: a face on the seam leaves no clean solid)
        if (upper) translate([s * nose_magnet_x - 7, y - 3, z - 1]) cube([14, 16, 10]);
        else hull() {
            translate([s * nose_magnet_x - 7, y - 3, z - 13]) cube([14, 4, 14]);
            translate([s * nose_magnet_x - 7, 0, 0]) yz_slab(14, [for (yy = [y - 3 : 1 : y + 13]) [yy, seam_z(yy) + 1]], 5);
        }
    }
// a solid along X (x from 0 to w) under a line in (Y, Z) given by points, `depth` deep
module yz_slab(w, pts, depth) rotate([90, 0, 90]) linear_extrude(w) polygon(concat(pts, [for (i = [len(pts) - 1 : -1 : 0]) pts[i] - [0, depth]]));
function nose_magnet_y() = nose_wall_y(nose_magnet_x) + 6;
// the seam's normal there, upward
function nose_magnet_n() = let(y = nose_magnet_y(), k = (seam_z(y + 0.5) - seam_z(y - 0.5))) [0, -k, 1] / norm([0, -k, 1]);
module dash() P(c_upper) difference() {
    union() {
        difference() {
            intersection() { upper_all(); translate([-200, -400, -100]) cube([400, 400 + hood_seam_y - 0.2, 300]); }
            cavity(); gear_pockets();
        }
        hood_ledge();
        cyd_posts();
        for (s = [-1, 1]) intersection() { nose_pad(s, true); above_belt(); }
    }
    cyd_opening();
    cyd_inserts();
    bezel_seat();
    dash_screws();
    magnet_pocket(magnet("nose, dash"));
    belt_trim_seat();
}
// the shadow line of the seam between the dash and the hood
module seam_line() P(c_dark) translate([0, 0, -0.7]) intersection() { upper_all(); translate([-200, hood_seam_y - 0.3, -100]) cube([400, 0.6, 300]); }
// the frame round the display: printed flat in silver, glued into its seat in the dash
module screen_bezel_outline() rrect([-cyd_window[0] / 2 - 5.5, -cyd_window[1] / 2 - 5.5], [cyd_window[0] / 2 + 5.5, cyd_window[1] / 2 + 5.5], 10);
module screen_bezel_shape() difference() {
    hull() {
        linear_extrude(0.1) screen_bezel_outline();
        translate([0, 0, 1.8 + trim_seat - 0.3]) linear_extrude(0.1) rrect([-cyd_window[0] / 2 - 3, -cyd_window[1] / 2 - 3], [cyd_window[0] / 2 + 3, cyd_window[1] / 2 + 3], 7.5);
    }
    translate([0, 0, -2]) linear_extrude(6) rrect([-cyd_window[0] / 2, -cyd_window[1] / 2], [cyd_window[0] / 2, cyd_window[1] / 2], 5);
}
module screen_bezel() P(c_chrome) on_dash() translate([0, 0, -trim_seat]) screen_bezel_shape();
// --- the beltline trim: a bead on the body's widest contour, from the middle of the nose back to the side walls'
// rear corners. It is one profile swept along the contour at the beltline, in two halves (the left one the
// right one's mirror image). Each half is printed lying on its back as the same sweep unrolled: the distance
// along the contour one way, the beltline's height the other. It is warmed, bent round the body and glued
// into its seat in the chassis (the seat runs on in the dash and the hood: the bead covers the seam).
function trim_end_y() = collar_rear_y - collar_corner_r;
// the stations along the contour, right half: [x, y, nx, ny]. The last 3 mm are sampled finely for the
// rounded end.
function trim_path() = let(y0 = plan_bow_cy - plan_bow_r)
    concat([[0, y0, 0, -1]],
           [for (p = outline(0)) if (p[0] > 0.01 && p[1] < trim_end_y() - 3.2) p],
           [for (k = [0 : 6]) [body_half_w, trim_end_y() - 3 + k / 2, 1, 0]]);
// the distance along the contour at the middle of the bead's thickness (what keeps its length when it is bent)
function trim_s(path) = let(mid = (belt_trim_t[1] - trim_seat) / 2,
        q = [for (p = path) [p[0] + mid * p[2], p[1] + mid * p[3]]])
    [for (i = 0, a = 0; i < len(q); a = a + (i + 1 < len(q) ? norm(q[i + 1] - q[i]) : 0), i = i + 1) a];
// the end's rounding: 1 along the bead, falling to 0.2 over its last 3 mm
function trim_f(s, len) = let(u = clamp((s - (len - 3)) / 3, 0, 1)) max(0.2, sqrt(1 - u * u));
// the profile across the bead: [out of the body, up from the beltline], counter-clockwise; its back lies in
// the seat. `seat` gives the seat's cut instead: the bead's back and height with a clearance, out past the skin.
function trim_profile(f, seat = false) = seat
    ? let(h = (belt_trim_t[0] / 2 + 0.1) * f) [[-trim_seat - 0.05, -h], [0.8, -h], [0.8, h], [-trim_seat - 0.05, h]]
    : let(h = belt_trim_t[0] / 2 * f, o = belt_trim_t[1] * f)
      concat([[-trim_seat, -h], [0, -h]], [for (a = [-75 : 15 : 75]) [o * cos(a), h * sin(a)]], [[0, h], [-trim_seat, h]]);
function _sweep_faces(n, m) = concat(
    [for (i = [0 : n - 2], j = [0 : m - 1]) [i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j]],
    [[for (j = [m - 1 : -1 : 0]) j]],
    [[for (j = [0 : m - 1]) (n - 1) * m + j]]);
// the right half on the body (flat = false), or unrolled and lying on its back (flat = true); seat: its seat
module trim_sweep(flat = false, seat = false) {
    path = trim_path();
    ss = trim_s(path);
    len_ = ss[len(ss) - 1];
    m = len(trim_profile(1, seat));
    pts = [for (i = [0 : len(path) - 1]) let(p = path[i], e = belt(p[1]))
           for (q = trim_profile(trim_f(ss[i], len_), seat))
               flat ? [ss[i], e + q[1], q[0] + trim_seat] : [p[0] + q[0] * p[2], p[1] + q[0] * p[3], e + q[1]]];
    polyhedron(points = pts, faces = _sweep_faces(len(path), m), convexity = 4);
}
module belt_trim_half(s) mirror([s < 0 ? 1 : 0, 0, 0]) trim_sweep();
module belt_trim() P(c_chrome) for (s = [-1, 1]) belt_trim_half(s);
module belt_trim_seat() for (s = [-1, 1]) mirror([s < 0 ? 1 : 0, 0, 0]) trim_sweep(seat = true);

// ------------------------------------------------------------------------------------------- chassis
// The motors hang in two pods under the console. A pod's opening takes the motor cartridge from below; the
// cartridge has no wall on the outboard side (the side cove is there), so the opening is not symmetric.
function pan_xi() = mot_body / 2 + bay_clr + wall + 0.2;     // the opening from the motor's axis toward the middle (carrier wall there)
function pan_xo() = mot_body / 2 + bay_clr + 0.2;            // ... and toward the outside (no carrier wall)
function pan_y0() = motor_y - pan_xi();                      // its front edge (carrier wall there)
function pan_y1() = motor_y + mot_body / 2 + bay_clr;        // its rear edge: the motor's rear face (no wall there)
module pan_2d(s, gx = 0, gy = 0, r = 0.6) translate([s * knob_x, 0]) mirror([s < 0 ? 1 : 0, 0]) rrect([-pan_xi() - gx, pan_y0() - gy], [pan_xo() + gx, pan_y1() + gy], r);
// The pan's four ears, one round each of its screws, in the right cartridge's frame (y0, y1: the pan's front
// and rear edges). The ear toward the middle reaches the face the cartridge is printed on; the outboard one
// has a 45 degree edge toward that face, so that the cartridge prints on its side without support. Each
// ear's pocket in the pod is closed at both ends and bridges (a tab across the whole pan would leave a
// 42 mm ceiling open toward the motor, and the ears' seat would print on supports).
module pan_ears_2d(y0, y1, grow = 0) {
    xi = pan_xi() - 0.2;
    t = pan_tab - 0.3;
    for (e = [[y0, -1], [y1, 1]]) let(yb = e[0], d = e[1]) offset(delta = grow) offset(r = 1.5, $fn = 16) offset(delta = -1.5) {
        polygon([[-xi, yb - d * 1.2], [-6, yb - d * 1.2], [-6, yb + d * t], [-xi, yb + d * t]]);
        polygon([[0.8, yb - d * 1.2], [18, yb - d * 1.2], [18, yb + d * t], [2 + t, yb + d * t], [2, yb]]);
    }
}
// the opening through the pod up into the console, and the pockets the pan's ears lie in
module pan_opening(s) {
    translate([0, 0, pod_z - 1]) linear_extrude(belly_z + wall + 3 - pod_z + 1) pan_2d(s);
    translate([s * knob_x, motor_y, pod_z - 1]) mirror([s < 0 ? 1 : 0, 0, 0]) linear_extrude(1 + pan_t + 0.05)
        pan_ears_2d(pan_y0() - motor_y, pan_y1() - motor_y, 0.25);
}
// a pod: a rounded block under the console round one motor. Its top is inside the body.
module pod(s) hull() for (x = [-pan_xi() - pod_wall + pod_r, pan_xo() + pod_wall - pod_r], f = [0, 1])
    translate([s * (knob_x + x), f == 0 ? pan_y0() - pod_end[0] + pod_r : pan_y1() + pod_end[1] - pod_r, 0]) rpost(pod_r, pod_z, belly_z + 14, f == 0 ? pod_r : pod_edge_r);
module hatch_shape(grow = 0) rrect([-hatch_half_w - grow, hatch_y[0] - grow], [hatch_half_w + grow, hatch_y[1] + grow], 7);
// the hatch's two ears, one at each end, and the screw in each: countersunk from below into an insert in a
// boss on the console floor
function hatch_mid() = (hatch_y[0] + hatch_y[1]) / 2;
function hatch_screw_x() = hatch_half_w + hatch_ear[0] / 2;
module hatch_ears_2d(grow = 0) for (s = [-1, 1]) translate([s * (hatch_half_w + hatch_ear[0] / 2 - 2), hatch_mid()])
    rrect([-hatch_ear[0] / 2 - 2 - grow, -hatch_ear[1] / 2 - grow], [hatch_ear[0] / 2 + 2 + grow, hatch_ear[1] / 2 + grow], 3 + grow);
module hatch_bosses() for (s = [-1, 1]) translate([s * hatch_screw_x(), hatch_mid(), belly_z + wall - 0.01]) cylinder(d = insert_hole_d + 2 * insert_wall, h = insert_len + 1.5, $fn = 40);
// (the insert is pressed in from above, inside the console; the screw pulls it onto the boss's floor)
function hatch_insert_z() = belly_z + wall + 1.2;             // the insert's lower face
module hatch_holes() for (s = [-1, 1]) translate([s * hatch_screw_x(), hatch_mid(), 0]) {
    translate([0, 0, belly_z + hatch_ear[2] - 0.5]) cylinder(d = m3_clear_d, h = hatch_insert_z() - belly_z - hatch_ear[2] + 0.6, $fn = 24);
    translate([0, 0, hatch_insert_z()]) cylinder(d = insert_hole_d, h = insert_len + 0.5, $fn = 24);
}
// the inserts for the motor cartridges' pan screws, in the pods' end walls above the tabs
function pan_screws(s) = [for (x = [-12, 12], y = [pan_y0() - pan_tab / 2 + 0.15, pan_y1() + pan_tab / 2 - 0.15]) [s * knob_x + x, y]];
module pan_inserts() for (s = [-1, 1], p = pan_screws(s)) translate([p[0], p[1], pod_z + pan_t + 0.04]) cylinder(d = insert_hole_d, h = insert_len + 0.5, $fn = 24);
// the dash's two posts on the console floor, each with an insert at its top
module dash_posts() for (s = [-1, 1]) translate([s * dash_screw_x, dash_screw_y, belly_z + 1]) cylinder(d = insert_hole_d + 2 * insert_wall, h = dash_post_top() - belly_z - 1, $fn = 40);
module dash_post_inserts() for (s = [-1, 1]) translate([s * dash_screw_x, dash_screw_y, dash_post_top() - insert_len - 0.3]) cylinder(d = insert_hole_d, h = insert_len + 1, $fn = 24);
// The sill under the rear of the bottom plate carries the kickstand: two cheeks beside the panel (the feet
// are under them), a wall behind the tail, a centre knuckle, and the STOP RIB. The rib's sloped face is where
// the top face of the panel's tail arrives when the panel has opened stand_open: the panel cannot open further.
function stand_foot_y() = hinge_y - stand_len;
function plate_under() = -plate_t - hinge_z;                 // the bottom plate's underside above the hinge axis
// the rib, in (Y, Z) from the hinge axis
module stop_rib_2d() {
    a = stand_open; h = stand_t / 2 + stand_stop_clr;
    zb = stand_t / 2 + 0.35;                                 // its underside: just above the stowed panel
    r1 = (zb - h * cos(a)) / sin(a);
    r2 = stand_tail - 0.3;
    function pt(r) = [-h * sin(a) + r * cos(a), h * cos(a) + r * sin(a)];
    polygon([pt(r1), pt(r2), [pt(r2)[0], plate_under() + 0.01], [-stand_rib_len, plate_under() + 0.01], [-stand_rib_len, zb]]);
}
module sill() {
    for (s = [-1, 1]) hull() for (x = [cheek_x[0] + 6, cheek_x[1] - 6], y = [cheek_y0 + 6, tongue_y - 6]) translate([s * x, y, 0]) rpost(6, pod_z, -plate_t + 0.01, 3);
    hull() for (s = [-1, 1]) translate([s * (cheek_x[0] + 1), tongue_y - 1.5, 0]) rpost(1.5, pod_z, -plate_t + 0.01, 1.2);
    translate([0, hinge_y, hinge_z]) yz(2 * cheek_x[0] + 2) stop_rib_2d();
    hull() {
        translate([0, hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(r = stand_t / 2 - 0.5, h = stand_knuckle_w, center = true, $fn = 40);
        // (its root reaches 0.5 into the plate: a root on the plate's underside leaves no clean solid)
        translate([-stand_knuckle_w / 2, hinge_y - 12, hinge_z + stand_t / 2 + 0.85]) cube([stand_knuckle_w, 9, 1]);
    }
}
module hinge_bore() translate([0, hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(d = stand_pin_d + 0.1, h = 2 * cheek_x[1] - 3, center = true, $fn = 24);
// the stop magnets lie this far behind the hinge, in the tail and in the rib's face opposite it
stop_magnet_y = 7.0;         // [C]
// the point of the stop rib's face opposite the point of the tail at (x, stop_magnet_y), and the face's normal into the rib
function stop_face_pt(x) = let(a = stand_open, h = stand_t / 2 + stand_stop_clr)
    [x, hinge_y + stop_magnet_y * cos(a) - h * sin(a), hinge_z + stop_magnet_y * sin(a) + h * cos(a)];
function stop_face_n() = [0, -sin(stand_open), cos(stand_open)];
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
module chassis() P(c_lower) difference() {
    union() {
        difference() {
            union() { intersection() { pebble(0); below_belt(); rear_cut(); } tongue(); for (s = [-1, 1]) pod(s); }
            cavity();
            toy_pocket();
        }
        nest_ribs();
        for (s = [-1, 1]) cove_back(s);
        sd_tunnel();
        sill();
        hatch_bosses();
        dash_posts();
        for (s = [-1, 1]) intersection() { nose_pad(s, false); below_belt(); }
    }
    for (s = [-1, 1]) { pan_opening(s); cove_cut(s); }
    pan_inserts();
    hatch_holes();
    translate([0, 0, belly_z - 1]) linear_extrude(1 + hatch_ear[2] + 0.05) hatch_ears_2d(0.25);
    dash_post_inserts();
    for (m = ["nose, chassis", "stowed, console", "open, stop rib"]) magnet_pocket(magnet(m));
    belt_trim_seat();
    cove_at(-1) translate([0, 0, -10]) cylinder(d = switch_hole_d, h = 20);
    cove_at(-1, usb_at) translate([0, 0, -10]) linear_extrude(20) usb_2d(0.2);
    cove_at(1) translate([0, 0, -10]) cylinder(d = jack_thread_d + 0.3, h = 20);
    translate([0, 0, belly_z - 1]) linear_extrude(wall + 2) hatch_shape();
    sd_mouth_cut();
    // slots for the hood's lugs, the bores of the thumb screws and the counterbores their knobs stand in
    for (s = [-1, 1]) { lug(s, lock_y, lock_lug, 0.4); lug(s, front_lug_y, front_lug, 0.4); }
    lock_bore();
    for (s = [-1, 1]) translate([s * lock_floor(), lock_y, lock_z]) rotate([0, s * 90, 0]) cylinder(d = lock_knob[0] + 0.6, h = 10, $fn = 64);
    hinge_bore();
}
module belly_hatch() P(c_lower) difference() {
    union() {
        translate([0, 0, belly_z]) linear_extrude(wall) hatch_shape(-0.3);
        translate([0, 0, belly_z]) linear_extrude(hatch_ear[2]) hatch_ears_2d();
    }
    for (s = [-1, 1]) translate([s * hatch_screw_x(), hatch_mid(), belly_z]) m3_countersunk(5);
}
// rubber feet under the sill's cheeks (the front pair is on the motor cartridges' pans)
cheek_foot = [(cheek_x[0] + cheek_x[1]) / 2, (cheek_y0 + tongue_y) / 2];      // [C]
module feet() P(c_dark) for (s = [-1, 1]) translate([s * cheek_foot[0], cheek_foot[1], table_z]) cylinder(r = 6, h = foot_h + 0.01);
// dome feet on the chin: what the machine stands on when the kickstand is open
function chin_pad() = let(o = [60, plan_bow_cy - sqrt(plan_bow_r * plan_bow_r - 3600)], d = 4.5,
        e = belt(o[1]), z = e - (e - belly_z) * ell(d / roll_bot_nose)) [o[0], o[1] + d, z];
module chin_pads() P(c_dark) for (s = [-1, 1]) translate([s * chin_pad()[0], chin_pad()[1], chin_pad()[2]]) sphere(r = chin_r, $fn = 32);

// ------------------------------------------------------------------------------------------- gears
// (P is always the outermost call, so that a section cuts every part in the machine's coordinates)
module at_knob(s) translate([s * knob_x, knob_y, 0]) children();
module at_motor(s) translate([s * knob_x, motor_y, 0]) children();
function socket_roof() = z_knob_top + 0.4;
module knob_gear(s) {
    zr = socket_roof();
    P(c_gear) at_knob(s) difference() {
        translate([0, 0, gear_z0]) linear_extrude(gear_w_knob) rotate(90 + 180 / z_knob_v2) gear2d_v2(gear_module, z_knob_v2);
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
// The bore is a press fit on the shaft and keyed to the shaft's flat where the flat is (shaft_flat_len from the
// shaft's end), as V1's printed pinions; an M3 set screw in a short insert in the hub bears on the flat (V1's
// pinions have an insert there too: SOT-MECH-002).
function pinion_key_z0() = shaft_top - shaft_flat_len + 0.5;
module pinion(s) P(c_pinion) at_motor(s) difference() {
    union() {
        // a tooth space faces the knob gear's tooth on the line of centres: half a pitch of turn for an even tooth count, none for an odd one
        translate([0, 0, pinion_z0]) linear_extrude(gear_w_pinion) rotate(-90 + (z_pinion_v2 % 2 == 0 ? 180 / z_pinion_v2 : 0)) gear2d_v2(gear_module, z_pinion_v2);
        translate([0, 0, motor_face_z + 3]) cylinder(d = pinion_hub_d, h = pinion_z0 - motor_face_z - 3 + 0.01, $fn = 64);
    }
    difference() {
        translate([0, 0, motor_face_z]) cylinder(d = mot_shaft_d + 2 * press_clr, h = 40, $fn = 48);
        translate([mot_shaft_d / 2 - motor_shaft_flat + press_clr, -5, pinion_key_z0()]) cube([mot_shaft_d, 10, 40]);
    }
    // the set screw: under the gear's disc, so that a hex key reaches it under the teeth; on the flat. Its
    // insert is pressed into the hub from outside; the screw's hole goes on to the bore
    translate([0, 0, pinion_screw_z()]) rotate([0, 90, 0]) {
        cylinder(d = m3_clear_d, h = pinion_hub_d, $fn = 24);
        translate([0, 0, pinion_hub_d / 2 - cyd_insert_len - 0.2]) cylinder(d = insert_hole_d, h = 10, $fn = 24);
    }
}
// as high as the flat allows (the screw's lower edge 1 mm above the flat's end): under the disc, the insert's
// hole reaches into it, which is solid there
function pinion_screw_z() = shaft_top - shaft_flat_len + 1 + m3_clear_d / 2 - 0.2;
function pinion_flat_r() = mot_shaft_d / 2 - motor_shaft_flat;     // the shaft's flat, from its axis
assert(pinion_screw_z() - 1.5 >= shaft_top - shaft_flat_len, "the pinion's set screw must bear on the shaft's flat");
assert(pinion_screw_z() + insert_hole_d / 2 <= pinion_z0 + gear_w_pinion - 2, "the set screw's insert must stay under the pinion's top");

// ------------------------------------------------------------------------------------------- motor cartridge
// carrier (plate on the motor's face, a front wall and a wall toward the middle down to the pan), the pan
// that closes the pod, the motor. It leaves downward with its pinion; the leads leave through a notch in the
// wall toward the middle. No wall on the outboard side (the side cove's back is there) or at the rear.
module mside(s) mirror([s < 0 ? 1 : 0, 0, 0]) children();      // the cartridge is drawn for the right side
// the cartridge's outlines: round corners, except at the face toward the middle (x = a[0]) that it is printed
// on, where a 45 degree chamfer keeps the corner off the bed without an overhang
module cart_2d(a, b, r) hull() {
    for (y = [a[1] + r, b[1] - r]) translate([b[0] - r, y]) circle(r = r, $fn = 32);
    polygon([[a[0], a[1] + r], [a[0] + r, a[1]], [a[0] + r, b[1]], [a[0], b[1] - r]]);
}
module motor_cartridge(s) {
    xi = pan_xi() - 0.2;          // the carrier toward the middle, wall included
    xo = pan_xo() - 0.2;          // ... and outboard: the motor's side and its clearance
    y0 = pan_y0() - motor_y;      // the cartridge in the motor's frame
    y1 = pan_y1() - motor_y;
    // one printed piece, printed lying on the face of its wall toward the middle (the plate, the pan and the
    // front wall then stand upright): the boss's bore points up there, so its top is a 45 degree point
    P(c_carrier) at_motor(s) mside(s) difference() {
        union() {
            translate([0, 0, motor_face_z]) linear_extrude(2.5) cart_2d([-xi, y0 + 0.2], [xo, y1 - 0.1], 3);
            // the walls: the front one stops short of the plate's outboard corner
            translate([0, 0, pod_z + pan_t - 0.01]) linear_extrude(motor_face_z - pod_z - pan_t + 0.5) difference() {
                cart_2d([-xi, y0 + 0.2], [xo, y1 - 0.1], 3);
                translate([-xi + wall, y0 + 0.2 + wall]) square([100, 100]);
                translate([xo - 3.5, y0 - 1]) square([10, 100]);
            }
            translate([0, 0, pod_z]) linear_extrude(pan_t) { cart_2d([-xi, y0 + 0.2], [pan_xo() - 0.3, y1 - 0.2], 2.5); pan_ears_2d(y0, y1); }
        }
        translate([0, 0, motor_face_z - 1]) linear_extrude(5) teardrop_2d(mot_boss_d + 0.6, 0);
        for (a = [-1, 1], b = [-1, 1]) translate([a * mot_hole_pitch / 2, b * mot_hole_pitch / 2, motor_face_z - 1]) cylinder(d = m3_clear_d, h = 5, $fn = 24);
        translate([-(xi - wall / 2), 0, belly_z + wall + 6]) cube([wall + 2, 12, 10], center = true);
        // the pan's four countersunk screws, into the inserts in the pod's end walls
        for (x = [-12, 12], y = [y0 - pan_tab / 2 + 0.15, y1 + pan_tab / 2 - 0.15]) translate([x, y, pod_z]) m3_countersunk(5);
    }
    P(c_motor) at_motor(s) translate([-mot_body / 2, -mot_body / 2, motor_bot_z]) cube([mot_body, mot_body, mot_len]);
    P(c_steel) at_motor(s) mside(s) {
        translate([0, 0, motor_face_z]) cylinder(d = mot_boss_d, h = mot_boss_h);
        translate([0, 0, motor_face_z]) cylinder(d = mot_shaft_d, h = mot_shaft_len);
        for (a = [-1, 1], b = [-1, 1]) translate([a * mot_hole_pitch / 2, b * mot_hole_pitch / 2, motor_face_z + 2.5]) cylinder(d = 5.5, h = 2);
        // the pan's screws, two in each tab: countersunk, flush with the pan
        for (x = [-12, 12], y = [y0 - pan_tab / 2 + 0.15, y1 + pan_tab / 2 - 0.15]) translate([x, y, pod_z]) cylinder(d1 = 6.0, d2 = 3.0, h = 1.5, $fn = 24);
    }
    // the front pair of feet is on the pans
    P(c_dark) at_motor(s) translate([0, 0, table_z]) cylinder(r = 8, h = foot_h + 0.01);
}

// ------------------------------------------------------------------------------------------- kickstand
// A solid panel between the motor pods. angle 0: stowed, flush with the pods' undersides, held by two
// magnets in the console's floor; stand_open: open, its tail against the stop rib (lib: sill()), held there
// by two more magnets. One steel pin through both cheeks, the centre knuckle and the panel.
module tail_2d() polygon([[0, stand_t / 2], [stand_tail, stand_t / 2], [stand_tail, stand_t / 2 - stand_tail_tip], [0, -stand_t / 2]]);
module at_hinge(angle) translate([0, hinge_y, hinge_z]) rotate([angle, 0, 0]) children();
module kickstand(angle = 0) at_hinge(angle) {
    hw = stand_w / 2;
    P(c_stand) difference() {
        union() {
            // the panel's edges are round, but on its upper face (the face it is printed on) a 45 degree bevel
            hull() for (x = [-1, 1], y = [0, -stand_len]) translate([x * (hw - stand_t / 2), y, 0]) bevel_ball(stand_t);
            // (turned half a facet, so that its facets do not lie in the panel's)
            rotate([0, 90, 0]) rotate(3.75) cylinder(d = stand_t, h = stand_w, center = true, $fn = 48);
            yz(stand_w) tail_2d();
        }
        // the notch the centre knuckle stands in, the pin's bore, the magnets' pockets
        translate([-stand_knuckle_w / 2 - 0.5, -14, -30]) cube([stand_knuckle_w + 1, 14 + stand_tail + 1, 60]);
        // the pin's bore: printed upside down, its top is the side away from the console
        yz(stand_w + 2) teardrop_2d(stand_pin_d + 0.3, -90);
        // (the table gives them in place, stowed: here they are in the panel's frame)
        translate([0, -hinge_y, -hinge_z]) for (m = ["stowed, kickstand", "open, kickstand"]) magnet_pocket(magnet(m));
    }
    // the rubber sleeve on the foot edge
    P(c_dark) difference() {
        hull() for (x = [-1, 1]) translate([x * (hw - 16), -stand_len, 0]) sphere(d = stand_t + 2 * stand_grip, $fn = 40);
        translate([-hw, -stand_len + 2.2, -20]) cube([2 * hw, 40, 40]);
    }
    P(c_steel) translate([0, -hinge_y, -hinge_z]) for (m = ["stowed, kickstand", "open, kickstand"]) magnet_body(magnet(m));
}
// the pin, and the magnets that stay in the body (the stop rib, the console's floor, the dash's nose)
module hinge_pins() P(c_steel) {
    translate([0, hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(d = stand_pin_d, h = 2 * cheek_x[1] - 4, center = true, $fn = 24);
    for (m = ["stowed, console", "open, stop rib", "nose, chassis", "nose, dash"]) magnet_body(magnet(m));
}

// ------------------------------------------------------------------------------------------- screws, inserts, magnets
// Every M3 screw of the machine, one line for each kind. Each screw into a printed part goes into a heat-set
// insert (the owner, 2026-12-09: "ensure that all posts requireing a m3 screw have a matching threaded insert
// area"); the motors' screws go into the motor's own thread.
//   [name, what it holds, part, insert length (0: the motor's thread), screw, screw length, start, wall from, places]
//   part        the printed part the insert is in (fastener_part())
//   places      [[point, direction], ...]: the centre of the insert's face toward the screw, and the unit vector
//               the screw points along, into the insert
//   start       where the screw begins along that vector, from the point (negative: before the face): the
//               head's bearing face, a countersunk head's top, or a set screw's outer end
//   wall from   from this depth the insert's hole lies wholly under the part's surface (a hole in a round
//               face starts under it)
// build_v2.py check proves for every line: the insert's hole is clear ("inserts"), insert_wall of material
// stands round it ("insert_walls"), no screw meets printed material outside its holes, so that none cuts its
// own thread or bottoms ("screws"), and the screw reaches insert_engage of its insert (report_v2.scad, 8).
function fasteners() = [
    ["dash", "the dash: two screws through the hood ledge into the posts on the console floor", "chassis",
        insert_len, "M3 x 8 countersunk", 8, -(ledge_top() - dash_post_top()), 0.3,
        [for (s = [-1, 1]) [[s * dash_screw_x, dash_screw_y, dash_post_top()], [0, 0, -1]]]],
    ["hatch", "the belly hatch: a screw in each ear, from below into the boss above it", "chassis",
        insert_len, "M3 x 8 countersunk", 8, -(hatch_insert_z() - belly_z), 0.3,
        [for (s = [-1, 1]) [[s * hatch_screw_x(), hatch_mid(), hatch_insert_z()], [0, 0, 1]]]],
    ["pan", "the motor cartridges' pans: four screws each, from below into the pods' end walls", "chassis",
        insert_len, "M3 x 8 countersunk", 8, -(pan_t + 0.04), 0.3,
        [for (s = [-1, 1]) for (p = pan_screws(s)) [[p[0], p[1], pod_z + pan_t + 0.04], [0, 0, 1]]]],
    ["display", "the display board: four screws from below, through the board into the dash's posts", "dash",
        cyd_insert_len, "M3 x 4 pan head", 4, -(cyd_pcb_t + 0.05), 0.3,
        [for (a = [-1, 1], b = [-1, 1]) [dash_pt([a * cyd_hole_dx / 2, b * cyd_hole_dy / 2, cyd_post_z0()]),
                                         [0, -sin(dash_angle), cos(dash_angle)]]]],
    ["hood", "the hood: each knob's screw, through the side wall into the rear lug", "hood",
        cyd_insert_len, "M3 x 8 cap, its head pressed into the printed knob", 8, -(lock_floor() + knob_floor - lug_x() - lock_lug[0]), 0.3,
        [for (s = [-1, 1]) [[s * (lug_x() + lock_lug[0]), lock_y, lock_z], [-s, 0, 0]]]],
    ["pinion", "the pinions: a set screw on the motor shaft's flat", "pinion",
        cyd_insert_len, "M3 x 6 set screw", 6, pinion_hub_d / 2 - pinion_flat_r() - 6, 1.0,
        [for (s = [-1, 1]) [[s * knob_x + pinion_hub_d / 2, motor_y, pinion_screw_z()], [-1, 0, 0]]]],
    ["motor", "the motors: four screws each, through the carrier's plate into the motor's thread", "cartridge",
        0, "M3 x 6 cap", 6, -2.5, 0,
        [for (s = [-1, 1], a = [-1, 1], b = [-1, 1]) [[s * knob_x + a * mot_hole_pitch / 2, motor_y + b * mot_hole_pitch / 2, motor_face_z], [0, 0, -1]]]],
];
module fastener_part(p) {
    if (p == "chassis") chassis();
    else if (p == "dash") dash();
    else if (p == "hood") hood();
    else if (p == "pinion") for (s = [-1, 1]) pinion(s);
    else if (p == "cartridge") for (s = [-1, 1]) motor_cartridge(s, $only = c_carrier);
    else if (p == "kickstand") kickstand(0, $only = c_stand);
    else assert(false, str("unknown part: ", p));
}
// every printed part that a screw passes through or into
module printed_parts() { chassis(); belly_hatch(); dash(); hood(); for (s = [-1, 1]) { pinion(s); motor_cartridge(s, $only = c_carrier); } hood_locks($only = c_chrome); }
// what an insert takes (its hole less 0.1 all round), the wall it needs round it, a screw's shank (0.05 under M3)
module insert_core(f) if (f[3] > 0) for (q = f[8]) along(q[0], q[1]) translate([0, 0, 0.05]) cylinder(d = insert_hole_d - 0.2, h = f[3] - 0.05, $fn = 24);
module insert_wall(f) if (f[3] > 0) for (q = f[8]) along(q[0], q[1]) difference() {
    translate([0, 0, f[7]]) cylinder(r = insert_hole_d / 2 + insert_wall - 0.05, h = f[3] - f[7], $fn = 48);
    translate([0, 0, f[7] - 1]) cylinder(r = insert_hole_d / 2 + 0.05, h = f[3] + 2, $fn = 48);
}
module screw_shank(f) for (q = f[8]) along(q[0], q[1]) translate([0, 0, f[6] + 0.3]) cylinder(d = 2.9, h = f[5] - 0.35, $fn = 16);

// Every magnet: [name, what it does, part, [diameter, thickness], floor, places]. places as above: the centre of the
// pocket's face (the magnet lies magnet_gap under it) and the unit vector into the pocket. floor: the printed
// material the pocket leaves behind the magnet (under the console's floor, a 0.4 skin the pull goes through).
// The pockets are cut from these lines; build_v2.py check proves 0.8 of material round each, and its floor
// behind it ("magnets").
magnet_gap = 0.1;            // [C] a magnet lies this far under its pocket's face
function magnets() = [
    ["nose, dash", "hold the dash's nose down on the chassis: in the dash, above the seam", "dash", stand_magnet, 1.0,
        [for (s = [-1, 1]) [[s * nose_magnet_x, nose_magnet_y(), seam_z(nose_magnet_y())], nose_magnet_n()]]],
    ["nose, chassis", "... and in the chassis, below it", "chassis", stand_magnet, 1.0,
        [for (s = [-1, 1]) [[s * nose_magnet_x, nose_magnet_y(), seam_z(nose_magnet_y())], -nose_magnet_n()]]],
    ["stowed, kickstand", "hold the kickstand stowed: in its panel", "kickstand", stand_magnet, 1.0,
        [for (s = [-1, 1]) [[s * stand_magnet_at[0], hinge_y - stand_magnet_at[1], hinge_z + stand_t / 2], [0, 0, -1]]]],
    ["stowed, console", "... and in the console's floor, from inside, under a skin", "chassis", stand_magnet, 0.4,
        [for (s = [-1, 1]) [[s * stand_magnet_at[0], hinge_y - stand_magnet_at[1], belly_z + 0.4 + stand_magnet[1] + magnet_gap], [0, 0, -1]]]],
    ["open, kickstand", "hold it open: in the tail", "kickstand", stop_magnet, 0.8,
        [for (s = [-1, 1]) [[s * 35, hinge_y + stop_magnet_y, hinge_z + stand_t / 2], [0, 0, -1]]]],
    ["open, stop rib", "... and in the stop rib's face", "chassis", stop_magnet, 0.8,
        [for (s = [-1, 1]) [stop_face_pt(s * 35), stop_face_n()]]],
];
function magnet(name) = let(i = search([name], magnets(), 1, 0)[0]) assert(i != [], str("no magnet ", name)) magnets()[i];
// the pocket reaches 3 mm out of its face (into the cavity, the other half or the air before it)
module magnet_pocket(m) for (q = m[5]) along(q[0], q[1]) translate([0, 0, -3]) cylinder(d = m[3][0] + 2 * magnet_clr, h = 3 + m[3][1] + magnet_gap, $fn = 48);
module magnet_body(m) for (q = m[5]) along(q[0], q[1]) translate([0, 0, magnet_gap]) cylinder(d = m[3][0], h = m[3][1] - 0.02, $fn = 48);
module magnet_wall(m) for (q = m[5]) along(q[0], q[1]) let(r = m[3][0] / 2 + magnet_clr, d = m[3][1] + magnet_gap) {
    difference() {
        translate([0, 0, 0.3]) cylinder(r = r + 0.8, h = d - 0.3, $fn = 48);
        translate([0, 0, -1]) cylinder(r = r + 0.05, h = d + 2, $fn = 48);
    }
    translate([0, 0, d + 0.05]) cylinder(r = r, h = m[4] - 0.1, $fn = 48);
}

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
mod_at = [-47, -40];      // [D]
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
// cables, lying on the console's floor. USB: from the right-angle plug at the display board's right end, down
// behind the card's recess, across in front of the motors (held by two clips) to the socket in the left cove.
// 12 V: from the jack in the right cove across the same way to the button in the left cove, and back to the
// terminal strip. The motors' leads and the bus to the display board.
module cables_ref() {
    zm = mod_z() + 2.5;
    zb = belly_z + wall;                           // the console's floor
    fy = motor_front_y;                            // the motors' front faces: these cables cross in front of them
    ci = knob_x - pan_xi();                        // the cartridges' faces toward the middle
    pz = usb_plug_z0() + usb_plug[2] / 2;
    px = cyd_pcb_l / 2 + 0.6 + usb_plug[0] / 2;
    fx = body_half_w - cove_floor_in;              // the coves' floors
    u = cove_pt(usb_at);
    P("#16181b") tube([dash_pt([px, usb_plug_y0() + 1, pz]), dash_pt([px, usb_plug_y0() - 6, pz - 3]), [40, fy - 16.5, zb + 2.2], [-50, fy - 16.5, zb + 2.2], [-82, fy - 19.5, 2],
        [-(fx - wall - usb_socket[2] - 4), u[0], u[1]], [-(fx - wall - usb_socket[2]), u[0], u[1]]], usb_cable_d);
    P(c_lower) for (x = [-36, 30]) translate([x - 3, fy - 20, zb + 0.01]) difference() { cube([6, 7, 5.2]); translate([-1, 3.5, 2.3]) rotate([0, 90, 0]) cylinder(d = usb_cable_d + 0.4, h = 8, $fn = 20); translate([-1, 2.6, 3]) cube([8, 1.8, 4]); }
    jr = [fx - jack_body_len, cove_c[0], cove_c[1]];
    br = [-(fx - switch_body_depth), cove_c[0], cove_c[1]];
    P("#c0392b") tube([jr + [0, 1.2, 0], [74, fy - 11, 3], [50, fy - 10, zb + 1.4], [-50, fy - 10, zb + 1.4], [-74, fy - 11.5, 3], br + [0, -1.5, 0]], 2.2);
    P("#c0392b") tube([br + [0, 1.5, 0], [-78, fy - 7, 4], [-(ci - 5), fy - 5, 2], [-(ci - 8), -30, 2], [-52, -16, 3], [mod_at[0] + 4, mod_at[1] + 27, zm + 6]], 2.2);
    P("#1c1c1c") tube([jr + [0, -1.2, 0], [74, fy - 8.5, 3], [50, fy - 7.5, zb + 1.4], [-40, fy - 7.5, zb + 1.4], [-51, -38, 1], [-51, -18, 2], [mod_at[0] + 4, mod_at[1] + 30, zm + 6]], 2.2);
    // the motors' leads: out of the cartridges toward the middle, to the drivers
    mx = ci - 1;
    lz = belly_z + wall + 6;                       // the notch in the cartridge's wall
    P("#7f8790") tube([[mx, motor_y, lz], [mx - 6, motor_y + 2, lz + 3], [mod_at[0] + 79 + mod_a4988[0] + 1, mod_at[1] + 22, zm + 3.5]], 3);
    P("#7f8790") tube([[-mx, motor_y, lz], [-mx + 6, motor_y + 8, lz + 4], [-52, -12, 3], [-48, -5.6, 4], [44, -5.6, 4], [mod_at[0] + 79 + mod_a4988[0] + 1, mod_at[1] + 8, zm + 3.5]], 3);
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
