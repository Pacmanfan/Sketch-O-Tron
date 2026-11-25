// Sketch-O-Tron CAD — cable routing, revision 2.
//
//   * Motor leads: down the front of each motor pocket (there is free space
//     in front of the motor), through the cable port in the pocket wall into
//     the centre section (motor_mount.scad, motor_cable_port).
//   * Power: jack and switch are in the front wall of the centre section;
//     their wiring and the motor wiring stay low, on the base plate.
//   * Signals: the CYD is at the top of the centre section; its wiring drops
//     at the rear, away from the power wiring at the front.
//   * Tie points: every hole of the base plate's grid takes a cable tie
//     (electronics_compartment.scad); two tie bars stand in the front of the
//     motor pockets as strain relief for the motor leads.
include <../config.scad>
use <../lib/util.scad>

// Tie bar for the right-hand motor's leads: a bar across the pocket corner, hanging from the deck.
module motor_tie_bar() {
    box([motor_x - bay_half - 0.01, y_cav_front + 5, deck_z - 16], [motor_x - bay_half + 4, y_cav_front + 8, deck_z + 0.01]);
}

motor_tie_bar();
