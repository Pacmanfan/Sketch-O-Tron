// Sketch-O-Tron CAD — the MAIN BODY, revision 3: CONCEPT (REQ-CHAT-20261203-013).
//
// The next body in the spirit of the gear covers and 1950s "atomic age" cars:
// smooth curves, rounded edges, no square corner in sight. Every interface
// with another part is the one of revision 2 (main_bridge.scad), so the gear
// covers, pinion caps, gears, motors, CYD, clamps, base plate, name label,
// jack and switch fit it unchanged:
//
//   * the deck: its top plane deck_top, the motor bores and screws, the knob
//     gear journals, the cover seats and their slots, the screen opening;
//   * the centre cavity (the base plate's fit), the motor pockets, the CYD
//     bosses and its seat in the inner front wall, the clamp rails, front
//     shoes and side guides (clamp_body_add), the ears over the toy.
//
// What changes is the outside:
//
//   * the shell is the hull of horizontal slices (as the gear cover is): a
//     rounded "hood" edge of radius r3_nose rolls from the deck down to a
//     front face moved r3_nose forward of the old one; large plan corners at
//     the front; the sides bulge r3_flare at the belt line and are flush
//     with the gear covers at the deck; every bottom and rear edge rolled;
//   * the nose between the old front wall (now an inner wall that still seats
//     the CYD) and the new front face is hollow, closed below by a floor;
//   * the jack and the switch are in the new front face, as they were in the
//     old one (same wall thickness, X and Z), through clearance holes in the
//     inner wall; the label sits on the new front face;
//   * the microSD card is reached through a rounded scoop in the hood
//     (an open point: the card is about r3_nose behind it);
//   * the ears' edges are rounded (bullnose) and the skirt under them set in;
//   * the base plate screws go into heat-set inserts in the posts (M3
//     machine screws), the posts thicker and flared into the deck.
//
// Print: upside down, deck on the bed, as revision 2.
include <../config.scad>
use <../lib/util.scad>
use <motor_mount.scad>
use <cyd_enclosure.scad>
use <cable_management.scad>
use <access_panels.scad>
use <clamp_system.scad>

r3_yf = y_front - r3_nose;          // the new front face
r3_xs = x_out + r3_flare;           // the sides at the belt line
r3_zt = deck_top - r3_hood_h;       // where the hood starts to roll
r3_cc = [r3_xs - r3_corner[0], r3_yf + r3_corner[1]];   // centre of the right front corner's ellipse

// ---- the outer shell -----------------------------------------------------------------------------------------
// Extents of the slice at height z: [front Y, side X, rear Y, front corner radius, rear corner radius].
function _roll(r, t) = r - sqrt(max(r * r - t * t, 0));      // inset of a roll of radius r at distance t from its tangent point
function r3_front(z) = z < r3_bottom_f ? r3_yf + _roll(r3_bottom_f, r3_bottom_f - z)
                     : z > r3_zt ? y_front - r3_nose * sqrt(max(1 - pow((z - r3_zt) / r3_hood_h, 2), 0)) : r3_yf;   // elliptical hood
function r3_side(z) = let(zt = deck_top - r3_top_r)
                      z < r3_bottom_r ? r3_xs - _roll(r3_bottom_r, r3_bottom_r - z)
                    : z < r3_belt ? r3_xs
                    : z < zt ? x_out + r3_flare * cos(90 * (z - r3_belt) / (zt - r3_belt))
                    : x_out - _roll(r3_top_r, z - zt);
function r3_rear(z) = let(rb = 1.0, rt = 2.0)
                      z < rb ? y_rear - _roll(rb, rb - z) : z > deck_top - rt ? y_rear - _roll(rt, z - (deck_top - rt)) : y_rear;
// The front corners are ellipses about a fixed centre r3_cc, shrinking with the insets of the front and the side.
function r3_slice(z) = let(f = r3_front(z), s = r3_side(z), b = r3_rear(z))
                       [f, s, b, [max(s - r3_cc[0], 1.5), max(r3_cc[1] - f, 1.5)], max(corner_r - (y_rear - b), 1)];
module r3_slice2d(sl, grow = 0) {
    offset(delta = grow) hull() for (m = [-1, 1]) {
        translate([m * r3_cc[0], r3_cc[1]]) scale(sl[3]) circle(r = 1, $fn = 96);
        translate([m * (sl[1] - sl[4]), sl[2] - sl[4]]) circle(r = sl[4]);
    }
}
// Heights of the slices: fine in the rolls, coarser between.
function r3_levels() = concat([for (t = [0 : 10 : 90]) r3_bottom_r * (1 - cos(t))], [for (t = [0 : 10 : 90]) r3_bottom_f * (1 - cos(t))],
                              [for (z = [r3_bottom_f + 2 : 3 : r3_zt - 1]) z],
                              [for (t = [0 : 5 : 90]) r3_zt + r3_hood_h * sin(t)],
                              [for (t = [0 : 15 : 90]) deck_top - r3_top_r + r3_top_r * sin(t)]);
module r3_shell(grow = 0, z0 = -1, z1 = 999) {
    hull() for (z = r3_levels()) if (z >= z0 && z <= z1)
        translate([0, 0, min(z, deck_top - 0.01)]) linear_extrude(0.01) r3_slice2d(r3_slice(z), grow);
}

// ---- the ears: the deck over the toy, rounded all round ------------------------------------------------------
module r3_ear() {
    r = deck_t / 2;
    hull() for (t = [-90 : 15 : 90]) translate([0, 0, deck_z + r + r * sin(t)]) linear_extrude(0.01) offset(delta = -(r - r * cos(t))) cover_seat_outline();
    // stiffening rim under the ear (over the toy, clear of its front face), set in from the rounded edge
    translate([0, 0, deck_z - ear_skirt_h]) linear_extrude(ear_skirt_h + 0.01) intersection() {
        difference() { offset(delta = -r) cover_seat_outline(); offset(delta = -r - skin) cover_seat_outline(); }
        translate([0, y_rear]) square([2 * r3_xs + 100, 200]);
    }
}

// ---- the side spear: a rounded bead along the straight side, under the gear cover, tapering to a point forward --------
module r3_spear() {
    n = 14;  y0 = y_rear - 5;  y1 = r3_cc[1] + 1;
    pts = [for (i = [0 : n]) let(t = i / n) [y0 + (y1 - y0) * t, r3_spear[0] + (r3_spear[1] - r3_spear[0]) * t * t, r3_spear[2] * (1 - 0.65 * t * t)]];
    for (i = [0 : n - 1]) hull() for (p = [pts[i], pts[i + 1]])
        translate([r3_side(p[1]) + r3_spear[3] * p[2] / r3_spear[2] - p[2], p[0], p[1]]) sphere(r = p[2], $fn = 24);
}

// ---- base plate posts with heat-set inserts ------------------------------------------------------------------
module r3_posts_add() {
    for (p = base_posts) {
        zcyl(r3_post_d, base_t, deck_z + 0.01, p);
        translate([p[0], p[1], deck_z - 4]) cylinder(d1 = r3_post_d, d2 = r3_post_d + 8, h = 4.01);     // flared into the deck
    }
}
module r3_posts_cut() {
    for (p = base_posts) {
        zcyl(insert_hole_d, base_t - 1, base_t + r3_insert_len + 0.5, p);       // the insert, pressed in from below
        zcyl(screw_clear_d, base_t, base_t + r3_insert_len + 6, p);             // room for the screw's end beyond it
        translate([p[0], p[1], base_t - 0.01]) cylinder(d1 = insert_hole_d + 1.2, d2 = insert_hole_d, h = 0.6);   // lead-in
    }
}

// ---- openings in the new front ---------------------------------------------------------------------------------
// A hole along Y through the front face, its outer edge rounded with radius re.
module r3_round_hole(x, z, d, re, y0, y1) {
    translate([x, y0, z]) rotate([-90, 0, 0]) rotate_extrude($fa = 3, $fs = 0.4)
        polygon(concat([[0, -1], [d / 2 + re, -1]], [for (t = [0 : 10 : 90]) [d / 2 + re - re * sin(t), re - re * cos(t)]], [[d / 2, y1 - y0], [0, y1 - y0]]));
}
module r3_front_cuts() {
    // jack and switch: mounting holes in the new front face (wall thickness, X and Z as in revision 2) ...
    translate([jack_x, r3_yf - 1, jack_z]) rotate([-90, 0, 0]) cylinder(d = jack_thread_d + 0.4, h = r3_wall + 2);
    translate([switch_x, r3_yf - 1, switch_z]) rotate([-90, 0, 0]) cylinder(d = switch_hole_d + 0.3, h = r3_wall + 2);
    // ... and room for their bodies in the inner wall
    for (x = [jack_x, switch_x]) translate([x, y_front - 1, jack_z]) rotate([-90, 0, 0]) cylinder(d = r3_body_clear_d, h = wall + 2);
    // the microSD scoop in the hood, in front of the card
    hull() for (s = [-1, 1]) r3_round_hole(sd_x + s * (r3_sd_scoop[0] - r3_sd_scoop[1]) / 2, sd_z, r3_sd_scoop[1], 2.5, r3_yf - 2, y_front + 0.5);
}

// ---- the body ----------------------------------------------------------------------------------------------------
module body_solid_r3() {
    difference() {
        union() { r3_shell(); both_sides() { r3_ear(); r3_spear(); } }
        box([-x_c, y_cav_front, -1], [x_c, y_cav_rear, deck_z]);                       // the centre cavity (base plate fit)
        both_sides() motor_pocket();
        // the hollow nose: the shell less its wall, in front of the inner (old front) wall, above its floor
        intersection() {
            r3_shell(-r3_wall);
            box([-r3_xs, r3_yf - 10, r3_floor], [r3_xs, y_front, deck_top]);
        }
    }
    both_sides() {
        zcyl(journal_d + 2 * journal_clr + 6, z_journal0, deck_z + 0.01, [knob_x, knob_y]);   // journal collar for the knob gear
        motor_pocket_ribs();
        motor_tie_bar();
        clamp_body_add();
    }
    cyd_mount_add();
    r3_posts_add();
}

module body_cuts_r3() {
    both_sides() {
        motor_deck_cuts();
        // speed-line louvres in the sides of the motor pockets: long horizontal slots, rounded ends and rounded outer lips
        for (i = [0 : 2]) let(z = r3_louvres[i], w = r3_louvres[3], l = 30 - 4 * i)
            hull() for (y = [motor_y - l / 2, motor_y + l / 2]) translate([x_out - wall - 1, y, z]) rotate([0, 90, 0]) {
                cylinder(d = w, h = wall + r3_flare + 3);
                translate([0, 0, wall + 1 + r3_flare - 1.2]) cylinder(d1 = w, d2 = w + 3, h = 1.5);
            }
        motor_cable_port();
        zcyl(journal_d + 2 * journal_clr, z_journal0 - 1, deck_top + 1, [knob_x, knob_y]);
        for (s = cover_snaps) snap_slot(s);
    }
    cyd_mount_cut();
    r3_posts_cut();
    r3_front_cuts();
}

module main_body_r3() {
    color($section ? p_body : c_body) difference() { body_solid_r3(); body_cuts_r3(); }
}

main_body_r3();
