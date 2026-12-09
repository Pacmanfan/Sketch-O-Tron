// Sketch-O-Tron V2 mechanical redesign — the concept model (SOT-MECH-011, REQ-CHAT-20261207-002).
//
// The complete V2 machine on the toy, drawn from config_v2.scad. It rests on ASSUMED values ([A]) where the
// measurements of documentation/measurements_required.md are still missing. Scene "print" draws the print set
// (PRINT, below; build_v2.py print), each part from the same modules, turned for the bed: gauges first
// (documentation/print_guide_v2.md).
// The assumptions are listed in documentation/assumptions_v2.md, the design in documentation/concept_v2.md.
//
// Set `scene` (python3 hardware/cad_v2/build_v2.py renders makes every picture):
//   "assembled"   the machine on the toy, kickstand stowed
//   "display"     standing on its kickstand, turned so that the table is level (`ground` draws the table)
//   "open"        the hood lifted off and the toy on its way out: the clamping interface
//   "nest"        hood and toy away: the bottom plate, its locating ribs, the side walls
//   "exploded"    every assembly pulled apart
//   "internals"   dash and hood away: motors, gears, display board, modules, cables
//   "section"     with `cut` = "knob" (through a knob's axis), "mid" (through the centre line) or "stand"
//                 (through the kickstand; `stand` sets its angle)
//   "check"       with `chk`: the volume two groups of parts share. It must be EMPTY (build_v2.py check)
//   "part"        with `part`: one body of the concept where it sits in the machine (build_v2.py stl exports
//                 each as a concept STL file; "parts" echoes the list)
//   "print"       with `part`: one file of the print set turned into its print orientation (build_v2.py print
//                 moves it onto the bed and exports it; "prints" echoes the list)
include <lib/parts_v2.scad>
use <lib/skin_v2.scad>
use <lib/gauges_v2.scad>

$fa = 3;      // [D] finer than the study's pictures: the round parts are seen close
$fs = 0.35;   // [D]

scene  = "assembled";   // [D]
ground = false;         // [D] draw the table
stand  = -1;            // [D] kickstand angle; -1: as the scene needs
chk    = "none";        // [D] the interference check drawn by scene "check"
part   = "none";        // [D] the body drawn by scene "part"

// --- the stand's geometry: the angle the machine takes on its kickstand, and how safely it stands there.
// It stands on the two dome feet of the chin (radius chin_r) and on the sleeve of the panel's foot edge.
foot_r = stand_t / 2 + stand_grip;                         // [C]
function stand_foot(a) = [hinge_y - stand_len * cos(a), hinge_z - stand_len * sin(a)];            // [Y, Z] of the foot edge's axis
function display_angle(a) = let(s = chin_pad(), f = stand_foot(a)) atan2(s[2] - f[1], f[0] - s[1]) + asin((foot_r - chin_r) / norm([f[0] - s[1], f[1] - s[2]]));
function along(p, a) = let(s = chin_pad(), t = display_angle(a)) (p[0] - s[1]) * cos(t) - (p[1] - s[2]) * sin(t);   // distance behind the chin's feet, on the table
function table_after(a) = let(s = chin_pad(), t = display_angle(a)) s[1] * sin(t) + s[2] * cos(t) - chin_r;        // the table's height once the machine is turned by display_angle
com_machine = [-20, 6];                                    // [A] centre of gravity of the machine alone, [Y, Z]: estimated from the parts (A-13)
com_toy     = [toy_d / 2, toy_t / 2];                      // [A] the toy's: its middle (A-13)
com_all     = (com_machine * machine_mass + com_toy * toy_mass) / (machine_mass + toy_mass);
tilt        = display_angle(stand_open);
base_len    = along(stand_foot(stand_open), stand_open);
com_at      = along(com_all, stand_open);
lean        = stand_open + tilt - 90;                      // the panel's lean from the vertical, foot to the rear
foot_load   = (machine_mass + toy_mass) * 9.81 * com_at / base_len;               // N on the foot edge
stop_moment = foot_load * stand_len * sin(lean) / 1000;                           // N m the stop holds
stop_arm    = (stand_t / 2 + 0.35 - (stand_t / 2) * cos(stand_open)) / sin(stand_open) / 2 + (stand_tail - 0.3) / 2;   // mm: middle of the contact band, from the hinge axis
echo(str("STAND opening ", stand_open, " deg -> display angle ", round(tilt * 10) / 10, " deg; panel ", stand_w, " x ", stand_len, " x ", stand_t, " mm leaning ", round(lean * 10) / 10,
         " deg back; support ", round(base_len), " mm long; centre of gravity ", round(com_at), " mm behind the chin feet (", round(100 * com_at / base_len),
         " % of the support); load on the foot edge about ", round(foot_load * 10) / 10, " N; the stop holds about ", round(stop_moment * 100) / 100, " N m on a contact band ",
         round((stand_tail - 0.3 - (stop_arm * 2 - (stand_tail - 0.3))) * 10) / 10, " mm deep and ", stand_w - stand_knuckle_w - 1, " mm wide, about ", round(stop_moment * 1000 / stop_arm), " N"));
echo(str("HEIGHTS above the toy's face: hood between the knobs ", crest_z - z_face, ", gear housings ", pont_z - z_face, ", hubcaps ", hub_top_z - z_face,
         " mm; table to the toy's lowest point ", -table_z, " mm; overall height ", hub_top_z - table_z, " mm; console underside ", -belly_z, " and motor pods ", -pod_z, " mm below the toy's lowest point; overall ", 2 * body_half_w, " x ", round(collar_rear_y - nose_y), " mm in plan, nose ", round(-nose_y * 10) / 10, " mm in front of the toy"));
echo(str("DRIVE ", z_pinion_v2, " : ", z_knob_v2, " at ", cd_v2, " mm; motor face at Z ", motor_face_z, ", motor bottom ", motor_bot_z, "; motor, boss and shaft ", mot_len + mot_shaft_len, " mm"));

module machine(hood_dz = 0, toy_d_ = [0, 0, 0], with_toy = true, with_hood = true, with_dash = true, with_inside = true, stand_a = 0, ex = 0) {
    translate([0, 0, -ex * 0]) { chassis(); feet(); chin_pads(); belt_trim(); }
    translate([0, 0, -ex * 42]) belly_hatch();
    translate([0, 0, -ex * 42]) modules_ref();
    for (s = [-1, 1]) {
        translate([s * ex * 0, 0, -ex * 62]) { motor_cartridge(s); pinion(s); }
        translate([s * ex * 46, 0, 0]) side_panel(s);
    }
    translate([0, 0, -ex * 112]) kickstand(stand_a);
    translate([0, 0, -ex * 24]) hinge_pins();
    for (s = [-1, 1]) translate([s * ex * 30, 0, 0]) intersection() { hood_locks(); translate([s * 200, 0, 0]) cube(400, center = true); }
    if (with_inside) { translate([0, 0, ex * 30]) { cyd_board(); screen_image(); } cables_ref(); }
    if (with_dash) translate([0, 0, ex * 58]) { dash(); screen_bezel(); if (with_hood && ex == 0 && hood_dz == 0) seam_line(); }
    if (with_toy) translate(toy_d_ + [0, 0, ex * 18]) { toy(); for (s = [-1, 1]) knob_gear(s); }
    if (with_hood) translate([0, 0, hood_dz + ex * 96]) { hood(); hood_felt_strips(); bezel_rings(); badge(); }
}
module table(z, y0 = -105, y1 = 215) color("#ddd7cc") translate([0, 0, z - 1.5]) linear_extrude(1.5) rrect([-150, y0], [150, y1], 12);

// --- groups of parts for the interference checks (scene "check")
module structure() { chassis(); dash(); belly_hatch(); }
module upper() { hood(); bezel_rings(); badge(); }
module drive() for (s = [-1, 1]) { motor_cartridge(s); pinion(s); }
module toy_gears() for (s = [-1, 1]) knob_gear(s);
module toy_body() { translate([0, 0, ridge_h]) linear_extrude(toy_t - ridge_h) rrect([-toy_side, 0], [toy_side, toy_d], toy_corner_r);
    linear_extrude(ridge_h) difference() { rrect([-toy_side + ridge_in, ridge_in], [toy_side - ridge_in, toy_d - ridge_in], 1);
        rrect([-toy_side + ridge_in + ridge_w, ridge_in + ridge_w], [toy_side - ridge_in - ridge_w, toy_d - ridge_in - ridge_w], 1); } }
module knobs() for (s = [-1, 1]) translate([s * knob_x, knob_y, z_face]) cylinder(d = knob_d, h = knob_h);

if (scene == "assembled") { machine(stand_a = stand < 0 ? 0 : stand); if (ground) table(table_z); }
else if (scene == "display") {
    a = stand < 0 ? stand_open : stand;
    t = display_angle(a);
    s = chin_pad();
    zt = table_after(a);                                        // the table, after the turn
    rotate([t, 0, 0]) machine(stand_a = a);
    if (ground) table(zt, -80, 130);
}
else if (scene == "open") machine(hood_dz = 46, toy_d_ = [0, 0, 24]);
else if (scene == "nest") machine(with_toy = false, with_hood = false);
else if (scene == "exploded") machine(ex = 1);
else if (scene == "internals") machine(with_hood = false, with_dash = false);
else if (scene == "section") machine(stand_a = stand < 0 ? 0 : stand);
else if (scene == "check") {
    // nothing stands over the drawing window
    if (chk == "window") intersection() { translate([-window_x0, window_y0, z_face - 1]) cube([2 * window_x0, window_h, 120]);
        union() { structure(); upper(); toy_gears(); hood_locks(); belt_trim(); } }
    // the toy and its knobs touch nothing but the felt and the knob gears' sockets
    else if (chk == "toy") intersection() { toy_body(); union() { structure(); upper(); drive(); kickstand(0); hood_locks(); } }
    else if (chk == "knobs") intersection() { knobs(); union() { structure(); upper(); drive(); toy_gears(); } }
    // the gears turn free of the body, and the pair meshes without the teeth touching
    else if (chk == "gears") intersection() { union() { toy_gears(); for (s = [-1, 1]) pinion(s); } union() { structure(); upper(); hood_locks(); } }
    else if (chk == "mesh") intersection() { toy_gears(); for (s = [-1, 1]) pinion(s); }
    // motors, their carriers, the board, the modules and the cables fit inside
    else if (chk == "drive") intersection() { drive(); union() { structure(); upper(); kickstand(0); } }
    else if (chk == "inside") intersection() { union() { cyd_board(); modules_ref(); } union() { structure(); upper(); drive(); kickstand(0); } }
    else if (chk == "panels") intersection() { union() { for (s = [-1, 1]) side_panel(s); } union() { structure(); upper(); drive(); kickstand(0); cyd_board(); modules_ref(); } }
    else if (chk == "locks") intersection() { hood_locks(); union() { structure(); upper(); toy_body(); toy_gears(); } }
    else if (chk == "cables") intersection() { cables_ref(); union() { structure(); upper(); drive(); kickstand(0); toy_body(); } }
    // the kickstand, stowed, half open and open
    else if (chk == "stand") intersection() { union() { kickstand(0); kickstand(stand_open / 4); kickstand(stand_open / 2); kickstand(3 * stand_open / 4); kickstand(stand_open); } union() { structure(); drive(); toy_body(); hinge_pins(); } }
    // on its kickstand, nothing but the chin's dome feet and the foot edge's sleeve reaches the table
    else if (chk == "table") intersection() { rotate([tilt, 0, 0]) { structure(); upper(); drive(); hood_locks(); for (s = [-1, 1]) side_panel(s); }
        translate([-200, -200, table_after(stand_open) - 100 + 0.2]) cube([400, 500, 100]); }
    // lying flat, nothing but the feet reaches the table
    else if (chk == "flat") intersection() { union() { structure(); kickstand(0); hinge_pins(); for (s = [-1, 1]) side_panel(s); } translate([-200, -200, table_z - 100 + 0.5]) cube([400, 500, 100]); }
    // the hood lifts straight off over the hubcaps; the toy then lifts straight out with its gears; a motor leaves downward
    else if (chk == "hood_off") intersection() { for (dz = [4, 12, 24]) translate([0, 0, dz]) upper(); union() { toy_gears(); toy_body(); knobs(); structure(); drive(); } }
    else if (chk == "toy_out") intersection() { for (dz = [3, 10, 20, 34]) translate([0, 0, dz]) { toy_body(); toy_gears(); } union() { structure(); drive(); hood_locks(); } }
    else if (chk == "motor_out") intersection() { for (dz = [6, 20, 40]) translate([0, 0, -dz]) drive(); union() { structure(); upper(); toy_gears(); kickstand(0); } }
    // every M3 screw (lib: fasteners()): each insert's hole is clear and has its wall, and no screw meets
    // printed material outside its holes (none cuts its own thread, none bottoms)
    else if (chk == "inserts") for (f = fasteners()) intersection() { fastener_part(f[2]); insert_core(f); }
    else if (chk == "insert_walls") for (f = fasteners()) difference() { insert_wall(f); fastener_part(f[2]); }
    else if (chk == "screws") intersection() { union() for (f = fasteners()) screw_shank(f); printed_parts(); }
    // every magnet (lib: magnets()) has material round its pocket and behind it
    else if (chk == "magnets") for (m = magnets()) difference() { magnet_wall(m); fastener_part(m[2]); }
    else assert(false, str("unknown check: ", chk));
}
else if (scene == "part") one_part(part);
else if (scene == "parts") echo(PARTS = PARTS);
else if (scene == "print") print_part(part);
else if (scene == "prints") echo(PRINT = PRINT);
else assert(false, str("unknown scene: ", scene));

// ------------------------------------------------------------------------------------------- concept STL files
// Every body of the concept, for build_v2.py stl (REQ-CHAT-20261208-002: the owner asked for the models as STL
// files). [name, group, what it is]. Groups: "body" the shapes a print would be made from, "trim" the bright
// trim, "soft" felt and rubber, "bought" what is bought and only drawn here, "whole" the machine in one file.
// Each is drawn where it sits in the machine, so the files load together into the assembled machine. They are
// the concept's shapes, not turned for printing (the print set is PRINT, below).
// Not exported: the seam line and the picture on the screen, which are drawn for the renders only.
PARTS = [
    ["chassis", "body", "the lower body: bottom plate, side walls, console, kickstand cheeks and stop rib"],
    ["belly_hatch", "body", "the cover of the electronics bay, underneath"],
    ["dash", "body", "the sloped console top with the display opening"],
    ["hood", "body", "the lift-off cover over the knobs and gears"],
    ["kickstand_panel", "body", "the kickstand, stowed"],
    ["knob_gear_left", "body", "the left knob's gear with its hubcap (gear ring, cap and dot as one body)"],
    ["knob_gear_right", "body", "the right knob's gear with its hubcap"],
    ["pinion_left", "body", "the left motor's pinion"],
    ["pinion_right", "body", "the right motor's pinion"],
    ["motor_carrier_left", "body", "the left motor's cartridge: the carrier and the pan that closes its pod, one piece"],
    ["motor_carrier_right", "body", "the right motor's cartridge"],
    ["bezel_rings", "trim", "the two rings round the hubcaps"],
    ["badge", "trim", "the badge on the hood"],
    ["hood_knobs", "trim", "the hood's two printed thumb knobs (each on an M3 x 8 cap screw)"],
    ["screen_bezel", "trim", "the frame round the display"],
    ["belt_trim", "trim", "the trim line round the body"],
    ["hood_felt_strips", "soft", "the felt under the hood that rests on the toy"],
    ["feet", "soft", "the four feet: two under the body, two on the motor pans"],
    ["chin_pads", "soft", "the two dome feet the machine stands on with the kickstand open"],
    ["kickstand_foot_sleeve", "soft", "the rubber sleeve on the kickstand's foot edge"],
    ["motor_left", "bought", "the left motor as measured, with its boss, shaft and screw heads"],
    ["motor_right", "bought", "the right motor"],
    ["hinge_pin_and_magnets", "bought", "the kickstand's steel pin and the twelve magnets (kickstand and the dash's nose)"],
    ["side_panel_left", "bought", "the power button and the USB panel socket"],
    ["side_panel_right", "bought", "the barrel jack"],
    ["display_board", "bought", "the display board with its connectors, the card and the USB plug"],
    ["electronics_modules", "bought", "the regulator, the expander and the two motor drivers as blocks"],
    ["cables", "bought", "the cable runs, with their two clips"],
    ["toy", "bought", "the Etch A Sketch as measured and assumed"],
    ["machine", "whole", "everything but the toy, in one file"],
    ["machine_on_the_toy", "whole", "everything with the toy, in one file"],
];
module one_part(p) {
    if (p == "chassis") chassis();
    else if (p == "belly_hatch") belly_hatch();
    else if (p == "dash") dash();
    else if (p == "hood") hood();
    else if (p == "kickstand_panel") kickstand(0, $only = c_stand);
    else if (p == "knob_gear_left") knob_gear(-1);
    else if (p == "knob_gear_right") knob_gear(1);
    else if (p == "pinion_left") pinion(-1);
    else if (p == "pinion_right") pinion(1);
    else if (p == "motor_carrier_left") motor_cartridge(-1, $only = c_carrier);
    else if (p == "motor_carrier_right") motor_cartridge(1, $only = c_carrier);
    else if (p == "bezel_rings") bezel_rings();
    else if (p == "badge") badge();
    else if (p == "hood_knobs") hood_locks($only = c_chrome);
    else if (p == "screen_bezel") screen_bezel();
    else if (p == "belt_trim") belt_trim();
    else if (p == "hood_felt_strips") hood_felt_strips();
    else if (p == "feet") { feet(); for (s = [-1, 1]) motor_cartridge(s, $only = c_dark); }
    else if (p == "chin_pads") chin_pads();
    else if (p == "kickstand_foot_sleeve") kickstand(0, $only = c_dark);
    else if (p == "motor_left") { motor_cartridge(-1, $only = c_motor); motor_cartridge(-1, $only = c_steel); }
    else if (p == "motor_right") { motor_cartridge(1, $only = c_motor); motor_cartridge(1, $only = c_steel); }
    else if (p == "hinge_pin_and_magnets") { hinge_pins(); kickstand(0, $only = c_steel); }
    else if (p == "side_panel_left") side_panel(-1);
    else if (p == "side_panel_right") side_panel(1);
    else if (p == "display_board") cyd_board();
    else if (p == "electronics_modules") modules_ref();
    else if (p == "cables") cables_ref();
    else if (p == "toy") toy();
    else if (p == "machine") { machine(with_toy = false); for (s = [-1, 1]) knob_gear(s); }
    else if (p == "machine_on_the_toy") machine();
    else assert(false, str("unknown part: ", p));
}

// ------------------------------------------------------------------------------------------- the print set
// What is printed, for build_v2.py print (REQ-CHAT-20261208-003: "let's focus on getting the models into a
// printable state"; a Bambu X1C, PLA, one colour per print). [name, group, how many, how it lies on the bed,
// supports, what it is]. Groups: "gauge" printed and used first, "part", "trim" (silver). supports: "none",
// or the hidden faces tree supports from the build plate may touch (the owner's decision for the large shells:
// never an outer surface or a fit). print_part() only turns a part: the command moves it onto the bed.
PRINT = [
    ["gauge_toy", "gauge", 1, "flat, the engraved face up", "none",
     "the toy gauge: drops over both knobs; ten slots read the toy's front edge, the window's near and side edges and the toy's sides"],
    ["gauge_motor", "gauge", 1, "flat, the walls and the collar standing up", "none",
     "the motor gauge: the carrier's screw plate and corner walls, and the pinion with its teeth trimmed off"],
    ["gauge_display", "gauge", 1, "flat, the dash's face on the bed, the posts up", "none",
     "the display gauge: the dash round the display, cut out of it; the board screwed to its posts shows the opening over the screen"],
    ["chassis", "part", 1, "upright, as in the machine", "tree, from the build plate only: under the bottom plate, the console's belly and the kickstand's bay, the pods' rebates and the hatch's ear pockets, and inside under the nose pads",
     "the lower body: console, motor pods, side walls, bottom plate with the locating ribs, the kickstand's sill"],
    ["dash", "part", 1, "tilted back 18 degrees: the screen's face level and up, the front of its seam on the bed", "tree, from the build plate only: inside, under the roof, the hood ledge and the display board's posts",
     "the console's top with the display opening and the front halves of the gear housings"],
    ["hood", "part", 1, "upright, standing on its four lugs", "tree, from the build plate only: under its underside (the face over the toy and the felt beam) and inside the gear housings",
     "the lift-off cover over the knobs and gears, held by two thumb screws"],
    ["knob_gear", "part", 2, "the teeth on the bed, the cap's dome up", "none",
     "a knob gear with its hubcap: presses onto a knob (the same part both sides)"],
    ["pinion", "part", 2, "the top face of the teeth on the bed, the hub up", "none",
     "a motor pinion, keyed to the shaft's flat, with an M3 set screw in a short insert (the same part both sides)"],
    ["motor_cartridge_right", "part", 1, "on the outer face of its wall toward the middle", "none",
     "the right motor's cartridge: the plate the motor is screwed to, its two walls and the pan that closes the pod"],
    ["motor_cartridge_left", "part", 1, "on the outer face of its wall toward the middle", "none",
     "the left motor's cartridge (the mirror image of the right one)"],
    ["kickstand", "part", 1, "upside down: the face toward the console on the bed", "none",
     "the kickstand's panel"],
    ["belly_hatch", "part", 1, "its outer face on the bed", "none",
     "the electronics hatch under the console, with its two screw ears"],
    ["screen_bezel", "trim", 1, "flat, the face that sits in its seat on the bed", "none",
     "the frame round the display, glued into its seat in the dash"],
    ["bezel_ring", "trim", 2, "flat", "none",
     "a ring round a hubcap, glued onto the gear housing's top"],
    ["hood_knob", "trim", 2, "standing on its underside, the screw's pocket up", "none",
     "a thumb knob for the hood: an M3 x 8 cap screw's head is pressed into its pocket"],
    ["badge", "trim", 1, "flat, the letters up", "none",
     "the name badge, glued into its seat in the hood (two pieces: the name and 3000)"],
    ["belt_trim_right", "trim", 1, "flat on its back, unrolled", "none",
     "the right half of the beltline bead: warmed, bent round the body from the middle of the nose back to the side wall's rear corner and glued into its seat in the chassis"],
    ["belt_trim_left", "trim", 1, "flat on its back, unrolled", "none",
     "the left half of the beltline bead (the mirror image of the right one)"],
];
module print_part(p) {
    if (p == "gauge_toy") gauge_toy();
    else if (p == "gauge_motor") gauge_motor();
    else if (p == "gauge_display") gauge_display();
    else if (p == "chassis") chassis();
    else if (p == "dash") rotate([-dash_angle, 0, 0]) dash();
    else if (p == "hood") hood();
    else if (p == "knob_gear") knob_gear(1);
    else if (p == "pinion") rotate([180, 0, 0]) pinion(1);
    else if (p == "motor_cartridge_right") rotate([0, -90, 0]) motor_cartridge(1, $only = c_carrier);
    else if (p == "motor_cartridge_left") rotate([0, 90, 0]) motor_cartridge(-1, $only = c_carrier);
    else if (p == "kickstand") rotate([180, 0, 0]) kickstand(0, $only = c_stand);
    else if (p == "belly_hatch") belly_hatch();
    else if (p == "screen_bezel") screen_bezel_shape();
    else if (p == "bezel_ring") bezel_ring();
    else if (p == "badge") badge_shape();
    else if (p == "hood_knob") lock_knob();
    else if (p == "belt_trim_right") trim_sweep(flat = true);
    else if (p == "belt_trim_left") mirror([1, 0, 0]) trim_sweep(flat = true);
    else assert(false, str("unknown print part: ", p));
}
