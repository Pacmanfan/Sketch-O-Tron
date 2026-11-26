// Sketch-O-Tron V1 attachment, revision 2 — central configuration.
// Low-profile body, all-gear drive, flat CYD, press-down mounting on the knobs.
//
// Every dimension of the design is here. Units: millimetres, degrees.
//
// STATUS TAGS (every parameter line carries one; build.py check enforces it)
//   [V] verified   measured on the physical part by the owner
//   [R] reference  taken from a named third-party model or drawing; NOT yet
//                  checked against the physical part (hardware/reference/*/SOURCES.md)
//   [P] placeholder provisional value for a part that is not selected or not
//                  measured yet; must be replaced before anything is printed to fit
//   [D] design     a choice made by this design; free to change
//   [C] computed   derived from the values above; do not edit
//
// COORDINATES (the toy lies flat on the table, drawing screen up)
//   X  to the right as the user sees it;  X = 0 is the centre line
//   Y  away from the user: Y = 0 is the toy's bottom edge (the edge nearest
//      the user), so the attachment's body is at negative Y ("front")
//   Z  up; Z = 0 is the TABLE: the lower edge of the body stands on it. The
//      back of the toy and the bottoms of both motors are toy_lift above it,
//      because the clamp hooks reach under the toy's back

/* [Rendering] */
$fa = 6;     // [D] facet angle
$fs = 0.5;   // [D] facet size

/* [Etch A Sketch — reference model "uamo", Printables 153135; not a verified 33700] */
eas_w            = 227.50;  // [R] body width
eas_h            = 186.00;  // [R] body depth on the table (bottom edge to top edge)
eas_t            = 31.90;   // [R] body height: table to front face
eas_corner_r     = 2.0;     // [R] corner radius in plan view
knob_spacing     = 188.88;  // [R] knob centre to centre: reference value 190.38 less 1.5, from the owner's test print of the body (one knob sat about 1.5 mm inward of its bore, 2026-11-25); approximate, measure it
knob_y           = 18.56;   // [R] knob axis behind the bottom edge
knob_d           = 28.29;   // [R] knob outer diameter (two adapter designs use a 28.3 bore)
knob_h           = 10.90;   // [R] knob top above the front face (another source says 14 for the knob itself)
knob_flutes      = 90;      // [R] number of flutes of the knurl (knob_fit "knurled" only)
knob_flute_depth = 0.35;    // [P] depth of the knurl flutes (unknown)
eas_screen_y0    = 45.0;    // [P] near edge of the drawing screen behind the bottom edge (unknown; keep-out check)
eas_screen_margin_x = 30.0; // [P] screen opening inset from the left/right body edge (unknown)
eas_screen_h     = 115.0;   // [P] depth of the screen opening (unknown; reference body only)

/* [CYD ESP32-2432S028 — manufacturer drawing and the "havenview" stand-in model] */
cyd_pcb_l        = 86.0;    // [R] PCB long side (manufacturer drawing)
cyd_pcb_w        = 50.0;    // [R] PCB short side (manufacturer drawing)
cyd_pcb_t        = 1.6;     // [P] PCB thickness (nominal; the stand-in model uses 1.5)
cyd_hole_dx      = 78.0;    // [R] mounting-hole pitch, long side (manufacturer drawing)
cyd_hole_dy      = 42.0;    // [R] mounting-hole pitch, short side (manufacturer drawing)
cyd_hole_d       = 3.2;     // [R] mounting-hole diameter (manufacturer drawing)
cyd_lcd_l        = 69.2;    // [R] LCD module long side (LCD datasheet)
cyd_lcd_w        = 50.0;    // [R] LCD module short side (LCD datasheet)
cyd_lcd_h        = 3.5;     // [R] top of the LCD/touch stack above the PCB (stand-in model; unverified)
cyd_active_l     = 57.6;    // [R] active area, long side (datasheet)
cyd_active_w     = 43.2;    // [R] active area, short side (datasheet)
cyd_active_dx    = 0.0;     // [P] offset of the active area from the PCB centre, long side (unknown)
cyd_ldr          = [-38.8, -14.1]; // [R] photoresistor on the FRONT of the board, [long side, short side] from the board centre: measured on the manufacturer's board image (Dimensions.png), assuming the two-pad footprint beside the corner hole is the photoresistor; not checked on the board
cyd_ldr_h        = 2.0;     // [P] height of the photoresistor above the PCB (unknown)
cyd_back_h       = 7.0;     // [P] tallest component on the back of the PCB (unknown)
cyd_usb_edge     = 1;       // [R] micro-USB is on the +long-side short edge of the board as modelled (+1) or the other (-1)
cyd_usb_offset   = -9.3;    // [R] USB centre from the board centre along the short side (stand-in model)
cyd_usb_w        = 7.8;     // [R] USB receptacle width (stand-in model)
cyd_usb_h        = 2.5;     // [R] USB receptacle height below the PCB (stand-in model)
cyd_sd_x0        = -2.6;    // [R] microSD socket, start along the long side (stand-in model; no access is provided in this revision)
cyd_sd_x1        = 12.4;    // [R] microSD socket, end along the long side (stand-in model)
cyd_sd_side      = -1;      // [R] microSD socket is on the -short-side long edge of the board as modelled (stand-in model and the manufacturer's board image agree): the same side as the photoresistor
cyd_sd_card_w    = 11.0;    // [R] width of a microSD card (standard)
cyd_sd_h         = 1.8;     // [R] microSD socket height below the PCB (stand-in model)
cyd_flip         = false;   // [D] false: USB end to the right, photoresistor at the left front, microSD edge toward the user. (true turns the board 180 deg in its plane.) The firmware turns the PICTURE to suit: SOT_DISPLAY_ROTATION in firmware/include/board.h

/* [Stepper motors — measured by the owner 2026-11-24, hardware/models/stepper-motor] */
motor_body       = 41.75;   // [V] body, square cross-section
motor_len        = 37.75;   // [V] body length (the motor stands on its rear face, shaft up)
motor_boss_d     = 22.0;    // [V] round boss diameter (approximate)
motor_boss_h     = 2.0;     // [V] boss height
motor_shaft_d    = 5.0;     // [V] shaft diameter
motor_shaft_len  = 20.0;    // [V] shaft length above the boss
motor_shaft_flat = 0.5;     // [D] depth of the flat the owner will grind on each shaft (shaft measures 4.5 mm across the flat); the pinion bore is keyed to it
shaft_flat_len   = 12.0;    // [D] length of the flat, measured down from the end of the shaft
motor_hole_pitch = 31.0;    // [P] mounting-hole square (assumed NEMA 17 value; not measured): the deck has four screw holes on this square
motor_screw_d    = 3.0;     // [P] mounting thread (assumed M3; not measured)
motor_thread_depth = 4.0;   // [P] usable thread depth in the motor face (unknown)
motor_angle      = 0;       // [D] motor position around its knob: 0 = straight toward the user; positive swings it outward (keeps the gear centre distance)

/* [Power parts — hole sizes and depths given by the owner 2026-11-24] */
jack_thread_d    = 11.0;    // [V] barrel jack: mounting hole diameter (owner)
jack_body_len    = 25.0;    // [V] barrel jack: clearance needed behind the panel (owner)
jack_nut_af      = 14.0;    // [P] barrel jack: nut across flats (not given)
jack_flat        = 0.0;     // [P] anti-rotation flat: distance removed from the round hole (0 = round hole)
jack_x           = 30.0;    // [D] jack position on the front wall (X)
switch_hole_d    = 12.5;    // [V] push-on/push-off switch: mounting hole diameter (owner)
switch_body_depth= 25.0;    // [V] switch: clearance needed behind the panel (owner)
switch_nut_d     = 16.0;    // [P] switch: diameter of its nut or collar on the panel (not given)
switch_x         = -30.0;   // [D] switch position on the front wall (X)

/* [Printing and fasteners] */
wall             = 2.4;     // [D] outer wall thickness
rear_wall        = 2.0;     // [D] thickness of the wall facing the toy's bottom edge
skin             = 2.0;     // [D] cover wall and roof thickness
base_t           = 2.0;     // [D] base plate thickness
fit_clr          = 0.25;    // [D] clearance for sliding fits between printed parts (per side)
press_clr        = 0.10;    // [D] clearance for press fits (per side); tune with the test coupons
screw_clear_d    = 3.4;     // [D] M3 clearance hole
screw_pilot_d    = 2.7;     // [D] M3 self-tapping pilot hole in printed plastic (use 4.0 for heat-set inserts)
screw_head_d     = 6.0;     // [D] M3 head clearance diameter
motor_csk_h      = 1.6;     // [D] depth of the countersinks for the motor screws in the deck (countersunk M3: heads flush, the gears pass over them)
corner_r         = 5.0;     // [D] outer corner radius of the body
toy_gap          = 1.0;     // [D] gap between the body and the toy's bottom edge (the body does not grip the toy)

/* [Gears — involute spur gears, one pinion and one knob gear per axis] */
gear_module      = 1.0;     // [D] module
gear_pressure    = 20;      // [D] pressure angle
gear_backlash    = 0.15;    // [D] backlash allowance per gear, at the pitch circle
z_pinion         = 39;      // [D] teeth of the motor pinion
z_knob           = 49;      // [D] teeth of the knob gear (ratio z_knob / z_pinion); a larger gear covers more of the toy around the knob
gear_w           = 7.0;     // [D] face width
gear_helix       = 25;      // [D] helix angle of the herringbone teeth (0 = straight spur teeth)
gear_lift        = 0.6;     // [D] gap between the deck and the underside of the gears
gear_clear       = 1.0;     // [D] gap between gear tips and the gear cover
pinion_hub_d     = 18.0;    // [D] pinion hub diameter (above the teeth)
pinion_hub_h     = 8.0;     // [D] pinion hub height
insert_hole_d    = 4.0;     // [P] hole for the M3 threaded (heat-set) insert in the hub (typical for a 4.6 mm insert; check the insert's data)
insert_len       = 5.0;     // [P] length of the insert

/* [Knob gear: the press-down interface on the toy's knobs] */
knob_fit         = "split"; // [D] "split" (compliant fingers with grip ribs, default), "ribs" (crush ribs in a closed bore), "plain" or "knurled"
knob_engage      = 8.0;     // [D] how far the gear's socket reaches down over the knob
knob_clr         = 0.25;    // [D] radial clearance of the socket on the knob
knob_grip        = 0.10;    // [D] radial interference of the grip ribs on the knob (was 0.15: too tight on the owner's test print)
grip_rib_r       = 3.0;     // [D] radius of the rounded grip ribs (wide, shallow ribs that are part of the finger wall)
grip_rib_len     = 6.0;     // [D] length of a grip rib along the knob, including its lead-in
grip_lead        = 1.5;     // [D] length of the ramp at the entry of each grip rib
knob_top_gap     = 2.0;     // [D] gap between knob top and socket ceiling (tolerance for the toy's thickness and knob height)
collet_wall      = 1.6;     // [D] finger wall thickness
collet_fingers   = 8;       // [D] number of fingers (and grip ribs)
collet_slot      = 1.2;     // [D] slot between fingers
journal_d        = 38.0;    // [D] diameter of the sleeve on which the knob gear runs in the deck
journal_wall     = 1.8;     // [D] sleeve wall
journal_len      = 7.5;     // [D] length of the journal (deck plus collar)
journal_clr      = 0.4;     // [D] radial clearance of the deck bore around the knob gear's sleeve (was 0.25: the gear scraped on the owner's test print)

/* [Body] */
deck_t           = 3.0;     // [D] top deck thickness
cavity_depth     = 56.0;    // [D] inside depth (Y) of the body
bay_clr          = 0.3;     // [D] clearance around the motor body in its pocket (taken up by the crush ribs)
bay_rib          = 0.1;     // [D] interference of the pocket's crush ribs on the motor body
boss_clr         = 0.15;    // [D] radial clearance of the deck bore on the motor's boss (the boss centres the motor)
snap_w           = 8.0;     // [D] width of a gear cover snap tongue
snap_t           = 1.4;     // [D] thickness of a snap tongue (the cover wall is thinned to this at the tongues)
snap_barb        = 0.6;     // [D] how far a snap barb hooks under the deck
snap_slit        = 1.0;     // [D] slit in the cover wall on each side of a tongue
snap_reach       = 2.6;     // [D] length of a tongue below the deck
ear_skirt_h      = 4.0;     // [D] stiffening rim under the part of the deck that reaches over the toy
vent_w           = 3.0;     // [D] ventilation slot width
vent_gap         = 4.0;     // [D] material between ventilation slots
cable_port       = [10, 12];// [D] cable openings between motor pockets and centre [Y, Z]

/* [CYD mounting] */
cyd_insert_d     = 4.0;     // [P] hole for the M3 threaded (heat-set) inserts of the board mounts (check the insert's data)
cyd_insert_len   = 3.0;     // [P] length of those inserts: SHORT ones, the deck is only as thick as the LCD stack there
cyd_boss_d       = 8.0;     // [D] diameter of the board mounts around the inserts
screen_recess    = 0.0;     // [D] screen surface below the deck top: 0 = flush (depends on cyd_lcd_h, which is not measured yet)
lcd_side_clr     = 0.3;     // [D] gap around the LCD module in the deck opening
ldr_hole_d       = 3.0;     // [D] light hole above the photoresistor
ldr_pocket_d     = 6.0;     // [D] pocket under the deck around the photoresistor
front_seat       = 1.2;     // [D] depth of the groove in the inside of the front wall that the board's front edge sits in (brings the card slot close to the outside)
cyd_front_gap    = 0.3;     // [D] gap between the board's front edge and the bottom of that groove
sd_open          = [20, 6]; // [D] opening in the front wall for the microSD card [width, height]
sd_scoop         = [20, 1.7]; // [D] rounded finger recess around the card opening: [sphere radius, depth into the wall]

/* [Clamps: swing arms with rear cam locks — docs/PHYSICAL_DESIGN_SPEC_CLAMP.md] */
toy_lift         = 5.0;     // [D] the toy's back (and the motors' bottoms) above the table: room for the hooks under the toy
side_clr         = 0.75;    // [D] gap between a side guide surface and the toy's side (the toy's width is a reference value)
clamp_y          = 56.0;    // [D] position of the clamps along the toy's side (Y of the pivot axles): behind the gear covers
pivot_d          = 4.0;     // [P] pivot axle: M4 hex head bolt assumed (the addendum's starting assumption); steel
pivot_len        = 35.0;    // [P] its length under the head
pivot_head_af    = 7.0;     // [P] its head across flats (ISO 4017 M4)
pivot_head_h     = 2.8;     // [P] its head height
pivot_nut_h      = 5.0;     // [P] height of the self-locking (nyloc) M4 nut
pivot_nut_af     = 7.0;     // [P] its size across flats
pivot_washer     = [9.0, 0.8]; // [P] M4 washer [outer diameter, thickness]
pivot_pitch      = 0.7;     // [R] thread pitch of M4 (standard)
pivot_hole       = 4.4;     // [D] hole for the axle in the printed parts
pivot_offset     = 9.7;     // [D] axle outside the toy's side edge
hub_r            = 7.0;     // [D] radius of the arm's hub around the axle (reinforced pivot area)
hub_h            = 8.5;     // [D] height of the hub
clamp_ground     = 0.5;     // [D] the arms hang this far above the table, so they swing without rubbing on it
hook_reach       = 12.0;    // [D] how far a hook reaches under the toy from its side edge
hook_w           = 22.0;    // [D] width of a hook (broad rear contact surface)
hook_edge        = 0.8;     // [D] chamfer on the edges of the hook's contact surface and of the shoes
arm_open         = 105;     // [D] swing of an arm from closed to open, degrees
arm_tail         = 20.0;    // [D] length of the thumb tab used to swing an arm
key_h            = 2.9;     // [D] height of the key on the hub that runs in the tower's groove (swing stops; locks the arm when lifted)
key_groove       = 1.2;     // [D] depth of that groove
cam_lift         = 1.5;     // [D] how far the cam lifts the hook (free play under the toy when released)
cam_over         = 0.15;    // [D] height of the crest the cam passes before its seat (over-centre); larger holds harder and needs more force
cam_ramp         = 45;      // [D] angle of lever travel over which the cam rises, degrees
cam_r            = [2.6, 6.6]; // [D] inner and outer radius of the cam track
cam_base_t       = 2.5;     // [D] thickness of the cam plate under the track
follower_h       = 3.0;     // [D] height of the two followers under the lever
lever_ring_t     = 4.0;     // [D] thickness of the lock lever
lever_len        = 42.0;    // [D] length of the lock lever from the axle
tower_block_h    = 11.0;    // [D] height of the solid part of a clamp tower that guides the axle
tower_half       = 11.5;    // [D] half length of a clamp tower along the toy's side
tower_cap_t      = 3.0;     // [D] thickness of the tower's flange that is screwed onto the deck
shoe_w           = 15.0;    // [D] width of the front shoe above each hook, inward from the toy's side
guide_lip        = [3.5, 4.0, 30.0, 12.0]; // [D] side guide under each ear: [thickness, Y from, Y to, lower end Z]
clamp_insert_d   = 4.0;     // [P] hole for the M3 threaded inserts that hold the towers (check the insert's data)
clamp_insert_len = 5.0;     // [P] length of those inserts
clamp_force      = 40;      // [D] clamping force per side used in the strength checks, N (not measured)
clamp_state      = "locked";// [D] view only: "locked", "closed" (arm in, lever released) or "open"

/* [Electronics] */
tray_pitch       = 10.0;    // [D] pitch of the mounting-hole grid in the base plate

/* [View] */
explode          = 0;       // [D] 0 = assembled, 1 = exploded (assemblies only)
install_lift     = 0;       // [D] the attachment raised above its seated position (installation view)

// ---------------------------------------------------------------------------
// Computed values — do not edit
// ---------------------------------------------------------------------------
knob_x      = knob_spacing / 2;                         // [C]
z_back      = toy_lift;                                 // [C] back of the toy
z_face      = eas_t + toy_lift;                         // [C] front face of the toy
z_knob_top  = z_face + knob_h;                          // [C]

// Gears
function pitch_r(z) = gear_module * z / 2;              // [C]
function tip_r(z)   = gear_module * (z / 2 + 1);        // [C]
function root_r(z)  = gear_module * (z / 2 - 1.25);     // [C]
function base_r(z)  = pitch_r(z) * cos(gear_pressure);  // [C]
drive_centre = pitch_r(z_pinion) + pitch_r(z_knob);     // [C] centre distance, from the gear geometry
drive_ratio = z_knob / z_pinion;                        // [C]
gear_overlap = gear_w / 2 * tan(gear_helix) / (PI * gear_module);   // [C] overlap ratio of one half of the herringbone
contact_ratio = (sqrt(pow(tip_r(z_pinion), 2) - pow(base_r(z_pinion), 2)) + sqrt(pow(tip_r(z_knob), 2) - pow(base_r(z_knob), 2)) - drive_centre * sin(gear_pressure)) / (PI * gear_module * cos(gear_pressure));   // [C]
motor_x     = knob_x + drive_centre * sin(motor_angle); // [C] motor axis (right side; the left is mirrored)
motor_y     = knob_y - drive_centre * cos(motor_angle); // [C]

// Heights
deck_z      = motor_len + toy_lift;                     // [C] underside of the deck = motor mounting face (motor bottom at Z = toy_lift: the motors hang from their screws)
deck_top    = deck_z + deck_t;                          // [C]
gear_z0     = deck_top + gear_lift;                     // [C] underside of the gear teeth
gear_top    = gear_z0 + gear_w;                         // [C]
cover_top   = gear_top + 1.0 + skin;                    // [C] top of the gear covers
shaft_top   = deck_z + motor_boss_h + motor_shaft_len;  // [C] end of the motor shaft: the highest point of the hardware
cap_top     = shaft_top + 1.0 + skin;                   // [C] top of the caps over the shaft ends

// Body outline
bay_half    = motor_body / 2 + bay_clr;                 // [C]
x_out       = motor_x + bay_half + wall;                // [C] outer face of the body
x_c         = motor_x - bay_half - wall;                // [C] half width of the centre cavity
y_rear      = -toy_gap;                                 // [C] rear face of the body
y_cav_rear  = y_rear - rear_wall;                       // [C]
y_cav_front = y_cav_rear - cavity_depth;                // [C]
y_front     = y_cav_front - wall;                       // [C] front face (toward the user)
r_cover_knob   = tip_r(z_knob) + gear_clear + skin;     // [C] cover radius around the knob gear
r_cover_pinion = tip_r(z_pinion) + gear_clear + skin;   // [C] and around the pinion

// Knob gear socket
socket_d    = knob_d + 2 * knob_clr;                    // [C]
collet_od   = socket_d + 2 * collet_wall;               // [C]
z_socket0   = z_knob_top - knob_engage;                 // [C] lower end of the socket
z_socket1   = z_knob_top + knob_top_gap;                // [C] socket ceiling
z_journal0  = deck_top - journal_len;                   // [C] lower end of the journal collar under the deck

// CYD
y_board_front = y_cav_front - front_seat + cyd_front_gap;   // [C] front edge of the board (the card slot is here)
cyd_y       = y_board_front + cyd_pcb_w / 2;            // [C] board centre: the board is seated into the front wall
z_pcb       = deck_top - screen_recess - cyd_lcd_h;     // [C] front (upper) face of the PCB
cyd_insert_depth = min(cyd_insert_len + 0.1, deck_top - 0.4 - z_pcb);   // [C] depth of the insert holes (a closed skin stays at the deck top)
flip        = cyd_flip ? -1 : 1;                        // [C]
ldr_xy      = [flip * cyd_ldr[0], cyd_y + flip * cyd_ldr[1]];   // [C] photoresistor in the assembly
usb_side    = cyd_usb_edge * flip;                      // [C] +1: USB opening right of the screen, -1: left
usb_y       = cyd_y + flip * cyd_usb_offset;            // [C]
sd_front    = cyd_sd_side * flip < 0;                   // [C] the microSD edge faces the user
sd_x        = flip * (cyd_sd_x0 + cyd_sd_x1) / 2;       // [C] centre of the card slot
sd_z        = z_pcb - cyd_pcb_t - cyd_sd_h / 2;         // [C] height of the card
z_elec_top  = z_pcb - cyd_pcb_t - cyd_back_h;           // [C] underside of the board's components: top of the electronics space

// Front panel
jack_r      = jack_nut_af / cos(30) / 2;                // [C] corner radius of the jack nut
panel_z     = base_t + 1.5 + max(jack_r, switch_nut_d / 2);   // [C] height of both front-panel parts above the table
jack_z      = panel_z;                                  // [C] jack axis
switch_z    = panel_z;                                  // [C] switch axis

// Fastener positions shared between parts
motor_holes = [for (x = [-1, 1], y = [-1, 1]) [x * motor_hole_pitch / 2, y * motor_hole_pitch / 2]];   // [C] motor screws, [dx, dy] from the motor axis
motor_screw_len = floor(deck_t + motor_thread_depth - 0.5);   // [C] countersunk motor screw, overall length (PLACEHOLDER thread depth)
lug_r       = 10.0;                                     // [D] radius of the cover's front lobe (carries the third snap)
lug_c       = [motor_x, y_cav_front + lug_r + 2.6];     // [C] its centre
// Gear cover snaps (right side): [centre x, centre y, wall radius, angle, barb direction: -1 toward the centre, +1 away]
cover_snaps = [[knob_x, knob_y, r_cover_knob, 40, -1], [knob_x, knob_y, r_cover_knob, 140, -1], [lug_c[0], lug_c[1], lug_r, -90, 1]];   // [C]
snap_len    = cover_top - skin - 1.5 - (deck_z - 0.15); // [C] free length of a snap tongue (slit up to near the cover roof)
base_posts  = [[-(x_c - 16), y_cav_front + 4], [x_c - 16, y_cav_front + 4], [-(x_c - 4), y_cav_rear - 4], [x_c - 4, y_cav_rear - 4]];   // [C] base plate screws

// Clamps (right side; the left is mirrored)
toy_side    = eas_w / 2;                                // [C] side edge of the toy
x_guide     = toy_side + side_clr;                      // [C] side guide surfaces
pivot_x     = toy_side + pivot_offset;                  // [C] pivot axle
hook_t      = toy_lift - clamp_ground - cam_lift;       // [C] thickness of a hook: what fits under the toy with the arm released
z_hub1      = clamp_ground + hub_h;                     // [C] top of an arm's hub, arm released
z_tower0    = z_hub1 + cam_lift + 0.5;                  // [C] underside of a clamp tower
z_slot0     = z_tower0 + tower_block_h;                 // [C] floor of the cam pocket
z_cam0      = z_slot0 + cam_base_t;                     // [C] low level of the cam track
z_lever0    = z_cam0 + follower_h;                      // [C] underside of the lock lever, released
z_nut1      = z_lever0 + lever_ring_t + pivot_washer[1] + pivot_nut_h;   // [C] top of the adjusting nut, released
z_bolt0     = clamp_ground + 0.3 + pivot_head_h;        // [C] underside of the bolt head (seat in the hub), released
z_bolt1     = z_bolt0 + pivot_len;                      // [C] end of the bolt, released
z_slot1     = z_bolt1 + cam_lift + 1.0;                 // [C] ceiling of the lock slot
tower_x1    = pivot_x + 8.5;                            // [C] outer face of a clamp tower
slot_half   = 7.3;                                      // [D] half width of the cam pocket
lever_turn  = 50 + cam_ramp - 7;                        // [C] lever travel from released to locked, degrees
tower_screws = [[toy_side - 7, clamp_y - 6.5], [toy_side - 7, clamp_y + 6.5]];   // [C] tower screws into the deck

// Colours of the previews
c_tower   = "#5b7fa6";   // [D]
c_arm     = "#3f9d6b";   // [D]
c_lever   = "#d9534f";   // [D]
c_cam     = "#e8c15a";   // [D]
c_body    = "#6f8fb3";   // [D]
c_cover   = "#4f6f94";   // [D]
c_gear    = "#f2a33a";   // [D]
c_pinion  = "#ffd166";   // [D]
c_base    = "#d6dee7";   // [D]
