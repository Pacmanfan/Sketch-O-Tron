// Sketch-O-Tron V1 attachment — central configuration.
//
// Every dimension of the design is here. Units: millimetres, degrees.
//
// STATUS TAGS (every parameter line carries one; build.py check enforces it)
//   [V] verified   measured on the physical part by the owner
//   [R] reference  taken from a named third-party model or drawing; NOT yet
//                  checked against the physical part (hardware/reference/*/SOURCES.md)
//   [P] placeholder provisional guess for a part that is not selected or not
//                  measured yet; must be replaced before anything is printed to fit
//   [D] design     a choice made by this design; free to change
//   [C] computed   derived from the values above; do not edit
//
// COORDINATES (the frame of the toy, lying flat on the desk, screen up)
//   X  to the right as the user sees the toy;  X = 0 is the centre line
//   Y  from the toy's bottom edge toward its top edge; Y = 0 is the bottom edge
//      (so "below the knobs" / "toward the user" is -Y)
//   Z  up; Z = 0 is the back face of the toy, Z = eas_t its front face

/* [Rendering] */
$fa = 6;     // [D] facet angle
$fs = 0.5;   // [D] facet size

/* [Etch A Sketch — reference model "uamo", Printables 153135; not a verified 33700] */
eas_w            = 227.50;  // [R] body width
eas_h            = 186.00;  // [R] body height (bottom edge to top edge)
eas_t            = 31.90;   // [R] body thickness, back face to front face
eas_corner_r     = 2.0;     // [R] corner radius in plan view
eas_back_edge_r  = 0.0;     // [P] radius/chamfer of the back edges the clips hook under (unknown)
knob_spacing     = 190.38;  // [R] knob centre to centre (single source)
knob_y           = 18.56;   // [R] knob axis above the bottom edge
knob_d           = 28.29;   // [R] knob outer diameter (two adapter designs use a 28.3 bore)
knob_h           = 10.90;   // [R] knob top above the front face (another source says 14 for the knob itself)
knob_flutes      = 90;      // [R] number of flutes of the knurl (profile "knurled" only)
knob_flute_depth = 0.35;    // [P] depth of the knurl flutes (unknown)
eas_screen_y0    = 45.0;    // [P] lower edge of the drawing screen above the bottom edge (unknown; keep-out check)
eas_screen_margin_x = 30.0; // [P] screen opening inset from the left/right body edge (unknown)
eas_screen_h     = 115.0;   // [P] height of the screen opening (unknown; reference body only)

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
cyd_back_h       = 7.0;     // [P] tallest component on the back of the PCB (unknown)
cyd_usb_edge     = 1;       // [R] micro-USB is on the +long-side short edge of the board as modelled (+1) or the other (-1)
cyd_usb_offset   = -9.3;    // [R] USB centre from the board centre along the short side (stand-in model)
cyd_usb_w        = 7.8;     // [R] USB receptacle width (stand-in model)
cyd_usb_h        = 2.5;     // [R] USB receptacle height below the PCB (stand-in model)
cyd_sd_x0        = -2.6;    // [R] microSD socket, start along the long side (stand-in model)
cyd_sd_x1        = 12.4;    // [R] microSD socket, end along the long side (stand-in model)
cyd_sd_side      = -1;      // [R] microSD socket is on the -short-side long edge of the board as modelled
cyd_sd_h         = 1.8;     // [R] microSD socket height below the PCB (stand-in model)
cyd_flip         = true;    // [D] true: board rotated 180 deg in its plane so the microSD edge is UP (card enters from the console top); the firmware must use the matching screen rotation

/* [Stepper motors — measured by the owner 2026-11-24, hardware/models/stepper-motor] */
motor_body       = 41.75;   // [V] body, square cross-section
motor_len        = 37.75;   // [V] body length
motor_boss_d     = 22.0;    // [V] round boss diameter (approximate)
motor_boss_h     = 2.0;     // [V] boss height
motor_shaft_d    = 5.0;     // [V] shaft diameter
motor_shaft_len  = 20.0;    // [V] shaft length above the boss
motor_hole_pitch = 31.0;    // [P] mounting-hole square (assumed NEMA 17 value; not measured)
motor_screw_d    = 3.0;     // [P] mounting thread (assumed M3; not measured)
motor_thread_depth = 4.0;   // [P] usable thread depth in the motor face (unknown)
motor_offset_l   = [0, 0];  // [D] extra [X, Y] offset of the left motor from its computed position
motor_offset_r   = [0, 0];  // [D] extra [X, Y] offset of the right motor

/* [Power parts — nothing selected yet] */
jack_thread_d    = 12.0;    // [P] barrel jack: mounting thread / body diameter
jack_nut_af      = 14.0;    // [P] barrel jack: nut across flats
jack_body_len    = 20.0;    // [P] barrel jack: length behind the panel incl. solder lugs
jack_flat        = 0.0;     // [P] anti-rotation flat: distance removed from the round hole (0 = round hole)
jack_face        = "right"; // [D] "right" or "left" end wall (see design_notes.md for why not the rear)
switch_cut_l     = 19.8;    // [P] switch panel cut-out, long side (typical small rocker; not selected)
switch_cut_w     = 13.0;    // [P] switch panel cut-out, short side
switch_body_depth= 22.0;    // [P] switch depth behind the panel incl. terminals
switch_bezel_l   = 21.0;    // [P] switch bezel outline, long side
switch_bezel_w   = 15.0;    // [P] switch bezel outline, short side
switch_panel_t   = 2.0;     // [P] panel thickness the switch snaps into

/* [Printing and fasteners] */
wall             = 3.0;     // [D] structural wall thickness
skin             = 2.4;     // [D] cover / secondary wall thickness
floor_t          = 2.4;     // [D] floor thickness
fit_clr          = 0.25;    // [D] clearance for sliding fits between printed parts (per side)
press_clr        = 0.10;    // [D] clearance for press fits (per side); tune with the test coupons
screw_clear_d    = 3.4;     // [D] M3 clearance hole
screw_pilot_d    = 2.7;     // [D] M3 self-tapping pilot hole in printed plastic (use 4.0 for heat-set inserts)
screw_head_d     = 6.0;     // [D] M3 pan/cap head clearance diameter
screw_head_h     = 3.0;     // [D] M3 head height allowance
corner_r         = 6.0;     // [D] outer corner radius of the housings

/* [Retention on the toy] */
use_pads         = true;    // [D] contact pads fitted (false: plain printed contact faces)
pad_t            = 1.5;     // [D] contact pad thickness (TPU)
pad_proud        = 0.5;     // [D] how far a pad stands proud of its recess
pad_l            = 20.0;    // [D] contact pad length
pad_w            = 10.0;    // [D] contact pad width
clip_len         = 30.0;    // [D] free length of a clip beam
clip_h           = 12.0;    // [D] clip beam height
clip_t           = 2.2;     // [D] clip beam thickness (bending direction)
clip_slot        = 1.2;     // [D] slot around a clip beam
clip_relief      = 2.6;     // [D] free space behind a clip beam
clip_nose        = 1.5;     // [D] how far a clip nose reaches under the toy
clip_nose_t      = 3.5;     // [D] nose height below the toy's back face (the toy's bottom edge is lifted by this much)
clip_preload     = 0.2;     // [D] interference of the clips when seated
clip_x           = [-56, -20, 20, 56]; // [D] centres of the clips on the bottom-edge wall
cheek_len        = 26.0;    // [D] length of the side cheeks along the toy's sides
cheek_h          = 26.0;    // [D] height of the side cheeks

/* [Transmission] */
transmission     = "belt";  // [D] "belt" (default) or "gear" (pinion + idler + knob gear); see design_notes.md
belt_pitch       = 2.0;     // [D] GT2
belt_w           = 6.0;     // [D] GT2 belt width
belt_len         = 200.0;   // [D] closed belt length (200 mm = 100 teeth, a common size)
belt_t           = 1.4;     // [D] belt thickness allowance
z_motor          = 20;      // [D] teeth on the motor pulley
z_knob           = 60;      // [D] teeth on the knob pulley (ratio z_knob / z_motor)
motor_pulley_od  = 16.0;    // [P] flange diameter of a purchased 20-tooth pulley (typical; not selected)
motor_pulley_len = 16.0;    // [P] overall length of a purchased pulley (typical)
gear_module      = 0.9;     // [D] gear option: module
gear_z_motor     = 14;      // [D] gear option: pinion teeth
gear_z_idler     = 37;      // [D] gear option: idler teeth
gear_z_knob      = 42;      // [D] gear option: knob gear teeth
gear_w           = 7.0;     // [D] gear option: face width
motor_adjust     = 3.0;     // [D] +/- travel of the motor in its slots (belt tension, alignment)
bearing          = [25, 32, 4]; // [D] knob spindle bearing, bore/outer/width: 6705 thin-section ball bearing
hex_af           = 10.0;    // [D] hex drive between knob pulley and knob cup, across flats
plate_t          = 5.0;     // [D] drive plate thickness
cover_h          = 20.0;    // [D] inside-to-top height of the belt cover above the drive plate

/* [Knob coupler] */
knob_profile     = "ribs";  // [D] "ribs" (crush ribs on a round bore), "round" or "knurled" (needs the real flute geometry)
knob_engage      = 8.0;     // [D] how far the cup reaches down over the knob
cup_clr          = 0.25;    // [D] radial clearance of the cup bore on the knob
cup_wall         = 2.0;     // [D] cup wall
cup_rib_n        = 12;      // [D] number of crush ribs
cup_rib_h        = 0.45;    // [D] crush rib height (interference with the knob = rib height - cup_clr)
cup_top_gap      = 0.6;     // [D] gap between knob top and cup ceiling
cup_roof         = 3.0;     // [D] cup ceiling thickness (the retaining screw threads into it)
cup_hex_len      = 5.0;     // [D] hex engagement length in the cup hub at the nominal position
float_up         = 2.0;     // [D] axial float of the cup above its nominal position
retain_screw_len = 30.0;    // [D] length of the M3 screw that keeps the cup on the spindle (sets how far the cup can drop)
cup_hub_d        = 20.0;    // [D] diameter of the cup hub around the hex

/* [Console and CYD mounting] */
display_tilt     = 30;      // [D] screen inclination from vertical, leaning back (spec: 25..35)
bezel_t          = 2.0;     // [D] bezel (front face) thickness; the screen is recessed by this plus lcd_gap
lcd_gap          = 0.3;     // [D] air gap between LCD surface and bezel (no pressure on the panel)
view_margin      = 1.0;     // [D] bezel opening larger than the active area by this much per side
console_half_w   = 52.0;    // [D] half width of the console
z_rim            = 30.0;    // [D] top of the bridge walls in the centre section (console sits on it)
console_top_min  = 82.0;    // [D] lowest allowed console top (raised automatically above the belt covers)
cyd_shift_u      = 5.0;     // [D] board moved up the face from its middle (brings the microSD edge close to the console top)
usb_open         = [13, 9]; // [P] opening for the micro-USB plug overmould [along the slope, across]
usb_plug_len     = 22.0;    // [P] length of a right-angle micro-USB plug body from the board edge
sd_well          = [24, 16];// [D] microSD access well in the console top [X, depth behind the board]

/* [Electronics compartment] */
tray_size        = [108, 38]; // [D] electronics tray [X, Y]
tray_t           = 2.0;     // [D] tray thickness
tray_pitch       = 10.0;    // [D] pitch of the mounting-hole grid in the tray
tray_lift        = 6.0;     // [D] tray height above the floor (wiring passes underneath)
vent_w           = 3.0;     // [D] ventilation slot width
vent_gap         = 4.0;     // [D] material between ventilation slots
cable_port       = [12, 12];// [D] cable openings between the compartments [Y, Z]

/* [View] */
explode          = 0;       // [D] 0 = assembled, 1 = exploded (assemblies only)

// ---------------------------------------------------------------------------
// Computed values — do not edit
// ---------------------------------------------------------------------------
knob_x      = knob_spacing / 2;                         // [C]
z_face      = eas_t;                                    // [C] front face of the toy
z_knob_top  = eas_t + knob_h;                           // [C]
z_desk      = -clip_nose_t;                             // [C] desk plane under the attachment
floor_top   = z_desk + floor_t;                         // [C]
edge_gap    = use_pads ? pad_proud : fit_clr;           // [C] gap between toy and locating walls
y_wall_face = -edge_gap;                                // [C] toy-facing side of the bottom-edge wall
y_wall_back = -edge_gap - wall;                         // [C]

// Transmission geometry
pd_motor    = belt_pitch * z_motor / PI;                // [C] pitch diameters (belt)
pd_knob     = belt_pitch * z_knob / PI;                 // [C]
function belt_centre(L, d1, d2) =                       // [C] centre distance for a closed belt
    let (b = 2 * L - PI * (d1 + d2)) (b + sqrt(b * b - 8 * (d2 - d1) * (d2 - d1))) / 8;
gear_centre = gear_module * (gear_z_motor + 2 * gear_z_idler + gear_z_knob) / 2;   // [C] pinion-idler-gear in line
drive_centre = transmission == "gear" ? gear_centre : belt_centre(belt_len, pd_motor, pd_knob);   // [C]
drive_ratio = transmission == "gear" ? gear_z_knob / gear_z_motor : z_knob / z_motor;             // [C]
motor_y     = knob_y - drive_centre;                    // [C] motor axis (before per-side offsets)

// Knob spindle stack (Z)
cup_od      = knob_d + 2 * cup_clr + 2 * cup_wall;      // [C]
z_cup_bottom= z_knob_top - knob_engage;                 // [C]
z_cup_ceil  = z_knob_top + cup_top_gap;                 // [C]
z_hex_floor = z_cup_ceil + cup_roof;                    // [C] bottom of the hex pocket in the cup
z_cup_top   = z_hex_floor + cup_hex_len + float_up;     // [C] top of the cup hub
journal_below = 1.0;                                    // [D] journal length below the drive plate
plate_z     = ceil(z_cup_top + float_up + journal_below + 0.01);   // [C] underside of the drive plate = motor mounting face
plate_top   = plate_z + plate_t;                        // [C]
pulley_z0   = plate_top + 0.5;                          // [C] underside of the knob pulley flange
flange_h    = 1.2;                                      // [D] pulley flange height (45 degree cone, prints without support)
drive_w     = transmission == "gear" ? gear_w : belt_w + 1.5;   // [C] width of the toothed zone
pulley_h    = drive_w + 2 * flange_h;                   // [C] knob pulley / knob gear height above its shoulder
pulley_top  = pulley_z0 + pulley_h;                     // [C]
belt_z      = pulley_z0 + flange_h + drive_w / 2;       // [C] mid-plane of belt or gears
z_hex_end   = z_hex_floor + float_up + 0.3;             // [C] lower end of the spindle hex
float_down  = z_cup_ceil + 0.3 + retain_screw_len - pulley_top - 0.5;   // [C] drop of the cup when off the toy (0.5 = washer)
cover_top   = plate_top + cover_h + skin;               // [C]
motor_z0    = plate_z - motor_len;                      // [C] underside of the motor body

// Bridge outline
bay_clr     = 0.6;                                      // [D] clearance around the motor body in its bay
boss_wall   = 7.0;                                      // [D] thickness of the bay front wall (takes the drive plate screws)
bay_half    = motor_body / 2 + bay_clr;                 // [C]
x_out       = knob_x + bay_half + wall;                 // [C] outer face of the housings
x_bay_in    = knob_x - bay_half - wall;                 // [C] centre-facing face of the bay walls
y_bay_front = motor_y - motor_body / 2 - motor_adjust - bay_clr;   // [C] inside of the bay front wall
y_front     = y_bay_front - boss_wall;                  // [C] front face of the attachment
x_cheek     = eas_w / 2 + edge_gap;                     // [C] toy-facing side of the cheeks
drive_half  = (x_out - x_bay_in) / 2;                   // [C] half width of drive plate and belt cover
y_drive_end = knob_y + drive_half;                      // [C] far end of drive plate and belt cover

// Console
console_top = max(console_top_min, cover_top + 2);      // [C]
face_len    = (console_top - z_rim) / cos(display_tilt);// [C] length of the tilted face
face_c      = face_len / 2 + cyd_shift_u;               // [C] centre of the CYD up the slope
y_shell_rear= y_wall_face - skin;                       // [C] rear plane of the console shell (the rear cover closes it)
pcb_n       = -(bezel_t + lcd_gap + cyd_lcd_h);         // [C] PCB front face behind the outer bezel surface
flip        = cyd_flip ? -1 : 1;                        // [C]
usb_side    = cyd_usb_edge * flip;                      // [C] +1: USB opening in the right console wall, -1: left
sd_up       = cyd_sd_side * flip > 0;                   // [C] microSD edge is the upper edge of the tilted board
sd_x_mid    = flip * (cyd_sd_x0 + cyd_sd_x1) / 2;       // [C]

// Colours of the previews
c_bridge  = "#6f8fb3";   // [D]
c_plate   = "#b4c3d3";   // [D]
c_cover   = "#4f6f94";   // [D]
c_console = "#4f6f94";   // [D]
c_drive   = "#f2a33a";   // [D]
c_coupler = "#ffd166";   // [D]
c_panel   = "#8ea6bf";   // [D]
c_pad     = "#111111";   // [D]
c_tray    = "#d6dee7";   // [D]

// Fastener and feature positions shared between parts
con_boss_x   = console_half_w - skin - 4.5;             // [C] console screws (from below): X
con_boss_yf  = y_front + 9;                             // [C] front pair
con_boss_yr  = -11.5;                                   // [D] rear pair
shoulder_x   = (console_half_w + x_bay_in) / 2;         // [C] shoulder cover screws
shoulder_y   = [y_front + wall + 5, y_wall_back - 5.5]; // [C]
ear_x        = 30;                                      // [D] rear cover, lower screws
ear_z        = z_rim + 5;                               // [C]
cover_lug_x  = console_half_w - skin - 4;               // [C] rear cover, upper screws
cover_lug_z  = console_top - skin - 4.5;                // [C]
plate_front  = [14, y_front + boss_wall / 2];           // [C] drive plate screws: [dx from the knob axis, Y]
plate_rear   = [bay_half - 2.9, y_wall_back - 4.5];     // [C]
belt_cover_screws = [[0, y_front + 8.5], [-17.3, y_drive_end - 5], [17.3, y_drive_end - 5]];   // [C] [dx, Y]
stop_post_d  = 8;                                       // [D] front-face stops under the drive plate
stop_posts   = [[-19.3, -13], [-19.3, 13]];             // [D] [dx, dy] from the knob axis (inboard side only: the knob is too close to the toy's edge for more)
z_stop       = z_face + (use_pads ? pad_t : 0);         // [C] lower end of the stop posts
skirt_z      = z_knob_top + 3.2;                        // [C] lower edge of the shroud around the knob drive
tray_y_c     = (y_front + wall + y_wall_back) / 2;      // [C] centre of the electronics tray
tray_boss    = [tray_size[0] / 2 - 5, tray_size[1] / 2 - 5];   // [C]
jack_r       = jack_nut_af / cos(30) / 2;               // [C] corner radius of the jack nut
jack_y       = y_wall_back - jack_r - 0.6;              // [C] jack axis
jack_z       = floor_top + jack_r + 0.4;                // [C]
jack_side    = jack_face == "left" ? -1 : 1;            // [C]
switch_x     = 28;                                      // [D] switch centre on the console top
switch_y     = y_shell_rear - skin - 4 - switch_cut_w / 2;   // [C]
// World position of a point given in the frame of the tilted console face:
// u = distance up the slope from the lower front edge, n = out of the face.
function face_y(u, n) = y_front + u * sin(display_tilt) - n * cos(display_tilt);   // [C]
function face_z(u, n) = z_rim + u * cos(display_tilt) + n * sin(display_tilt);     // [C]
