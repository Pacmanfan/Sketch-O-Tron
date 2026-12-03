// Sketch-O-Tron CAD — the MAIN BODY (revision 2): one printed part.
//
//   left motor pocket | centre section: flat CYD above, electronics below | right motor pocket
//
// A low box that stands on the table in front of the toy's bottom edge, with
// one continuous top DECK. The deck
//   * carries both motors: bosses in close bores, four screws each. The
//     pockets are open underneath; the motors hang toy_lift above the table,
//     level with the toy's back, which the clamp jaws hold at that height,
//   * is the bezel of the flat CYD in the middle,
//   * reaches back over the toy's two knobs ("ears"), where it holds the knob
//     gears in journal bores. Under each ear is a FRONT SHOE that rests on
//     the toy's front frame, and beside it a SIDE GUIDE that runs on as a
//     SIDE RAIL to the clamp; the clamp frames are separate parts pushed on
//     from the sides, their shoulders over the rails (clamp_system.scad).
// Switch and barrel jack are in the front wall. The bottom is closed by the
// base plate in the centre section (electronics_compartment.scad).
//
// Print: upside down, deck on the bed; everything else rises from it. No supports.
include <../config.scad>
use <../lib/util.scad>
use <motor_mount.scad>
use <cyd_enclosure.scad>
use <electronics_compartment.scad>
use <cable_management.scad>
use <access_panels.scad>
use <power_input.scad>
use <power_switch.scad>
use <clamp_system.scad>

// Plan outline of the box part of the body.
module body_footprint() { rrect([-x_out, y_front], [x_out, y_rear], corner_r); }
// Plan outline of the deck: the box plus the two ears.
module deck_outline() { body_footprint(); both_sides() cover_seat_outline(); }

module body_solid() {
    // walls
    difference() {
        linear_extrude(deck_z + 0.01) body_footprint();
        box([-x_c, y_cav_front, -1], [x_c, y_cav_rear, deck_z + 0.02]);
        both_sides() motor_pocket();
    }
    // deck
    translate([0, 0, deck_z]) linear_extrude(deck_t) deck_outline();
    both_sides() {
        // stiffening rim under each ear (over the toy, clear of its front face)
        translate([0, 0, deck_z - ear_skirt_h]) linear_extrude(ear_skirt_h + 0.01) intersection() {
            difference() { cover_seat_outline(); offset(delta = -skin) cover_seat_outline(); }
            translate([0, y_rear]) square([2 * x_out + 100, 200]);
        }
        // journal collar for the knob gear
        zcyl(journal_d + 2 * journal_clr + 6, z_journal0, deck_z + 0.01, [knob_x, knob_y]);
        motor_pocket_ribs();
        motor_tie_bar();
        clamp_body_add();
    }
    cyd_mount_add();
    base_posts_add();
}

module body_cuts() {
    both_sides() {
        motor_deck_cuts();
        motor_wall_vents();
        motor_cable_port();
        zcyl(journal_d + 2 * journal_clr, z_journal0 - 1, deck_top + 1, [knob_x, knob_y]);
        for (s = cover_snaps) snap_slot(s);
    }
    cyd_mount_cut();
    base_posts_cut();
    jack_cutout();
    switch_cutout();
}

module main_body() {
    color($section ? p_body : c_body) difference() { body_solid(); body_cuts(); }
}

main_body();
