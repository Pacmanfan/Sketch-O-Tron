// one module of the parts library, as the model draws it (every colour): for comparing two versions of the library
include <lib/parts_v2.scad>
use <lib/skin_v2.scad>
$fa = 3;
$fs = 0.35;
which = "none";
if (which == "chassis") chassis();
else if (which == "belly_hatch") belly_hatch();
else if (which == "dash") dash();
else if (which == "hood") hood();
else if (which == "kickstand_0") kickstand(0);
else if (which == "kickstand_55") kickstand(55);
else if (which == "knob_gear_r") knob_gear(1);
else if (which == "knob_gear_l") knob_gear(-1);
else if (which == "pinion_r") pinion(1);
else if (which == "motor_cartridge_r") motor_cartridge(1);
else if (which == "motor_cartridge_l") motor_cartridge(-1);
else if (which == "side_panel_l") side_panel(-1);
else if (which == "side_panel_r") side_panel(1);
else if (which == "hinge_pins") hinge_pins();
else if (which == "cyd_board") cyd_board();
else if (which == "modules_ref") modules_ref();
else if (which == "cables_ref") cables_ref();
else if (which == "toy") toy();
else if (which == "bezel_rings") bezel_rings();
else if (which == "badge") badge();
else if (which == "hood_locks") hood_locks();
else if (which == "screen_bezel") screen_bezel();
else if (which == "belt_trim") belt_trim();
else if (which == "feet") feet();
else if (which == "chin_pads") chin_pads();
else if (which == "hood_felt_strips") hood_felt_strips();
else if (which == "seam_line") seam_line();
else if (which == "screen_image") screen_image();
else assert(false, which);
