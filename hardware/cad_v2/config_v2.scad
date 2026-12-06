// Sketch-O-Tron V2 mechanical redesign — central configuration. CONCEPT SKELETON.
// Specification: docs/PHYSICAL_DESIGN_SPEC_V2.md (the owner's brief, verbatim). Requirement: SOT-MECH-011.
// Request: REQ-CHAT-20261205-023.
//
// What this file is: the shared parameters of V2 and the inputs of its reference geometry and layout study.
// What it is not: a design to print. V2 defines NO printable part until the measurements listed in
// documentation/measurements_required.md exist (the brief: "Do not guess missing measurements").
// V1 (hardware/cad/) is the current, printed design. Nothing here changes it.
//
// STATUS TAGS (every parameter line carries one; build_v2.py check enforces it)
//   [V] verified    measured on the physical part by the owner
//   [R] reference   from a named third-party model, drawing or datasheet; NOT checked against the physical part
//   [P] placeholder provisional; must be replaced by a measurement before anything is designed to fit it
//   [D] design      a choice of the design; free to change
//   [F] firmware    a value of the firmware or of the owner's machine profile, from the named file;
//                   build_v2.py check compares it with that file
//   [C] computed    derived from the values above; do not edit
// "= V1 name" after a tag: the same quantity as the parameter `name` in hardware/cad/config.scad.
// build_v2.py check fails when the two differ, so the two revisions cannot silently disagree about the toy,
// the motors or the board.
//
// COORDINATES (V2 references the toy itself, not a chassis that does not exist yet)
//   X  to the right as the user sees it; X = 0 is the toy's centre line
//   Y  away from the user; Y = 0 is the toy's bottom (front) edge, the edge nearest the user
//   Z  up from the toy's lowest point (the ridge under its back), with the toy lying flat.
//      The kickstand tilts the whole machine; these coordinates move with it.
//   (V1 measures Z from the table, with the toy's ridge v1_toy_lift + 0.2 above it.)

/* [Rendering] */
$fa = 6;     // [D] facet angle
$fs = 0.5;   // [D] facet size

/* [Etch A Sketch No. 33700 (classic): what is known] */
toy_w            = 227.50;  // [R] = V1 eas_w  body width (reference model, Printables 153135)
toy_d            = 186.00;  // [R] = V1 eas_h  body depth, bottom edge to top edge
toy_t            = 29.00;   // [V] = V1 eas_t  thickness from the ridge under the back to the front face, knobs not counted ("about 29.0", owner 2026-11-26)
toy_corner_r     = 2.0;     // [R] = V1 eas_corner_r  plan corner radius
ridge_h          = 2.5;     // [V] = V1 eas_ridge_h  ridge under the back: height (owner)
ridge_w          = 1.0;     // [V] = V1 eas_ridge_w  its width (owner)
ridge_in         = 3.0;     // [V] = V1 eas_ridge_in  its outer face in from the toy's edge (owner)
knob_spacing     = 189.50;  // [V] = V1 knob_spacing  knob centre to centre (owner, measured several times)
knob_y           = 18.56;   // [R] = V1 knob_y  knob axis behind the bottom edge (single reference model)
knob_d           = 28.29;   // [R] = V1 knob_d  knob diameter over the knurl (the printed sockets fit; not measured)
knob_h           = 10.90;   // [R] = V1 knob_h  knob top above the front face (another source says 14)
window_y0        = 45.0;    // [P] = V1 eas_screen_y0  near edge of the drawing window behind the bottom edge (UNKNOWN; sets the clamp's rear boundary and the largest knob gear)
window_margin_x  = 30.0;    // [P] = V1 eas_screen_margin_x  window inset from each side edge (UNKNOWN)
window_h         = 115.0;   // [P] = V1 eas_screen_h  window depth (UNKNOWN)

/* [The owned stepper motors (NEMA 17 class; model unknown) — measured by the owner 2026-11-24] */
m17_body         = 41.75;   // [V] = V1 motor_body  square body
m17_len          = 37.75;   // [V] = V1 motor_len  body length
m17_boss_d       = 22.0;    // [V] = V1 motor_boss_d  boss diameter (approximate)
m17_boss_h       = 2.0;     // [V] = V1 motor_boss_h  boss height
m17_shaft_d      = 5.0;     // [V] = V1 motor_shaft_d  shaft diameter
m17_shaft_len    = 20.0;    // [V] = V1 motor_shaft_len  shaft above the boss
m17_hole_pitch   = 31.0;    // [P] = V1 motor_hole_pitch  mounting-hole square (NEMA 17 value assumed, never measured)
m17_step_deg     = 1.8;     // [P] step angle (usual for this size; not confirmed: hardware/models/stepper-motor/README.md)

/* [NEMA 14 frame: the candidate class (no model chosen) — hardware/cad_v2/documentation/motor_comparison.md] */
m14_body         = 35.2;    // [R] square body, the largest the candidates' drawings allow (35.2 max: StepperOnline 14HS, SOYO SY35ST, Nanotec SC3518, Moons' 14HY)
m14_len_short    = 26.0;    // [R] shortest body length among the candidates compared (StepperOnline 14HS10-0404S, SOYO SY35ST26)
m14_len_long     = 39.5;    // [R] longest body length among the candidates compared (Nanotec SC3518M1204-A)
m14_boss_d       = 22.0;    // [R] boss (pilot) diameter
m14_boss_h       = 2.0;     // [R] boss height
m14_shaft_d      = 5.0;     // [R] shaft diameter (shafts 20.5 to 24 mm long, D-cut on most)
m14_hole_pitch   = 26.0;    // [R] mounting-hole square, M3
m14_step_deg     = 1.8;     // [R] step angle of the candidates compared

/* [Gears: the V1 pair, the baseline] */
gear_module      = 1.0;     // [D] = V1 gear_module
gear_pressure    = 20;      // [D] = V1 gear_pressure
gear_helix       = 25;      // [D] = V1 gear_helix  herringbone helix angle
gear_backlash    = 0.15;    // [D] = V1 gear_backlash  per gear, at the pitch circle
gear_w           = 7.0;     // [D] = V1 gear_w  face width
z_pinion_v1      = 39;      // [D] = V1 z_pinion
z_knob_v1        = 49;      // [D] = V1 z_knob
journal_clr      = 0.4;     // [D] = V1 journal_clr  radial play of the knob gear's sleeve in its bore (lets the centre distance move)

/* [V1 layout values the study keeps until V2's own are designed] */
toy_gap          = 1.0;     // [D] = V1 toy_gap  body to the toy's bottom edge
rear_wall        = 2.0;     // [D] = V1 rear_wall  wall between a motor pocket and the toy
bay_clr          = 0.3;     // [D] = V1 bay_clr  motor body to its pocket
wall             = 2.4;     // [D] = V1 wall  outer wall
skin             = 2.0;     // [D] = V1 skin  gear cover wall
gear_clear       = 1.0;     // [D] = V1 gear_clear  gear tips to the cover
cavity_depth     = 56.0;    // [D] = V1 cavity_depth  inside depth of V1's body in front of the toy
toy_lift         = 8.0;     // [D] = V1 toy_lift  V1's clamp jaws under the toy (the motors stand as high)
deck_t           = 3.0;     // [D] = V1 deck_t
gear_lift        = 0.6;     // [D] = V1 gear_lift  deck to the underside of the gears
window_clr       = 0.0;     // [D] least gap kept between a gear (or its cover) and the drawing window, in plan: 0 as V1 accepted (its cover is 0.05 from the PLACEHOLDER window corner); set a margin once the window is measured

/* [Firmware and the owner's machine profile] */
step_division    = 2;       // [F] core/hal/mcp23017.h kStepDivision: the A4988s are wired for half step (ADR-000210)
steps_per_unit   = 4.0;     // [F] core/configuration/settings.h stepsPerUnitX: 4 half-steps per drawing unit, also the owner's stored profile (docs/PERFORMANCE.md)
speed_default    = 90;      // [F] core/configuration/settings.h defaultSpeed, units/s
speed_max        = 120;     // [F] core/configuration/settings.h maxSpeed, units/s
accel            = 400;     // [F] core/configuration/settings.h acceleration, units/s^2
max_step_rate    = 1000;    // [F] core/motion/mcp_stepper.h maxStepRate: provisional limit of step events per second
area_units       = [559, 388]; // [V] the drawing area found by the owner's calibration, units (docs/PERFORMANCE.md, 2026-12-05)
speed_clean      = 120;     // [V] a rectangle inside the margin at this speed was "fast and accurate" (owner, 2026-12-05)
speed_lost       = 150;     // [V] at this speed a full-area rectangle along the edges ended about 5 mm short on motor X (2026-12-05)
lag_rate         = 720;     // [V] step events per second above which the executor lagged, motors free-running, bus at 100 kHz (2026-12-02)
mm_per_knob_rev  = 32;      // [P] stylus travel per knob turn: an unverified estimate used in docs/PERFORMANCE.md; NOT measured

/* [CYD ESP32-2432S028R — as V1 (manufacturer drawing and a community stand-in model)] */
cyd_pcb_l        = 86.0;    // [R] = V1 cyd_pcb_l
cyd_pcb_w        = 50.0;    // [R] = V1 cyd_pcb_w
cyd_pcb_t        = 1.6;     // [P] = V1 cyd_pcb_t
cyd_hole_dx      = 78.0;    // [R] = V1 cyd_hole_dx
cyd_hole_dy      = 42.0;    // [R] = V1 cyd_hole_dy
cyd_hole_d       = 3.2;     // [R] = V1 cyd_hole_d
cyd_lcd_l        = 69.2;    // [R] = V1 cyd_lcd_l
cyd_lcd_w        = 50.0;    // [R] = V1 cyd_lcd_w
cyd_lcd_h        = 3.5;     // [R] = V1 cyd_lcd_h
cyd_back_h       = 7.0;     // [P] = V1 cyd_back_h  tallest part on the back (UNKNOWN)
cyd_usb_offset   = -9.3;    // [R] = V1 cyd_usb_offset  micro-USB centre from the board centre along the short side
cyd_usb_w        = 7.8;     // [R] = V1 cyd_usb_w  receptacle width (stand-in model)
cyd_usb_h        = 2.5;     // [R] = V1 cyd_usb_h  receptacle height below the PCB
cyd_sd_x0        = -2.6;    // [R] = V1 cyd_sd_x0  microSD socket along the long side, from the board centre
cyd_sd_x1        = 12.4;    // [R] = V1 cyd_sd_x1
cyd_sd_h         = 1.8;     // [R] = V1 cyd_sd_h
cyd_study_y      = -34.9;   // [D] board centre in the layout study: where V1 puts it (V1 computes cyd_y = -34.9 from its body)
cyd_flip         = false;   // [D] = V1 cyd_flip  false: USB end to the RIGHT and the microSD edge toward the user, as built. The V2 brief wants USB on the LEFT (see layout_options.md)

/* [Power parts — given by the owner 2026-11-24] */
switch_hole_d    = 12.5;    // [V] = V1 switch_hole_d  push-on/push-off switch, panel hole
switch_body_depth = 25.0;   // [V] = V1 switch_body_depth  depth needed behind the panel
switch_nut_d     = 16.0;    // [P] = V1 switch_nut_d  its nut or collar (not given)
jack_thread_d    = 11.0;    // [V] = V1 jack_thread_d  barrel jack, panel hole
jack_body_len    = 25.0;    // [V] = V1 jack_body_len  depth needed behind the panel
jack_nut_af      = 14.0;    // [P] = V1 jack_nut_af  its nut across flats (not given)

/* [Preview colours: preview only, no part] */
c_toy     = "#d42a20";   // [D]
c_face    = "#cfcfcf";   // [D]
c_window  = "#555b61";   // [D]
c_band    = "#3f9d6b";   // [D]
c_m17     = "#6f8fb3";   // [D]
c_m14     = "#8e6bbf";   // [D]
c_ph      = "#ff00ff";   // [D] placeholder-derived geometry is drawn magenta
c_usb     = "#d9534f";   // [D]
c_sd      = "#2b6cb0";   // [D]

/* [View] */
view             = "reference";  // [D] main_v2.scad: "reference", "motor_options" or "cyd_sides"

// ---------------------------------------------------------------------------
// Computed values — do not edit
// ---------------------------------------------------------------------------
knob_x      = knob_spacing / 2;                         // [C] knob axis (right side; the left is mirrored)
toy_side    = toy_w / 2;                                // [C] side edge of the toy
knob_in     = toy_side - knob_x;                        // [C] knob axis in from the side edge
z_face      = toy_t;                                    // [C] the toy's front face (Z = 0 is its ridge)
z_knob_top  = z_face + knob_h;                          // [C]
window_x0   = toy_side - window_margin_x;               // [C] outer edge of the window (right side)
window_c    = [window_x0, window_y0];                   // [C] the window corner nearest the right knob
// distance from the knob axis to the window: to its corner when the knob is outside the window's X range and in front of it
knob_to_window = knob_x > window_x0 && knob_y < window_y0 ? norm([knob_x - window_x0, knob_y - window_y0]) : min(abs(knob_x - window_x0), abs(window_y0 - knob_y));   // [C]
clamp_band  = window_y0;                                // [C] depth of the clamping region: from the toy's front edge back to the window (brief section 4.1)

function pitch_r(m, z) = m * z / 2;                     // [C]
function tip_r(m, z)   = m * (z / 2 + 1);               // [C]
// the largest knob gear: its tip circle (with a cover: plus gear_clear and skin) stays window_clr outside the window
knob_tip_max_cov  = knob_to_window - window_clr - skin - gear_clear;   // [C] with a V1-style cover over the gear
knob_tip_max_bare = knob_to_window - window_clr;        // [C] with no cover between the gear and the window
function z_knob_max(m, tip) = floor(2 * (tip / m - 1));  // [C] most teeth whose tip circle fits in radius tip
// smallest centre distance with the motor in front of the toy's bottom edge, axis straight toward the user (V1's topology)
function cd_min_front(body) = knob_y + toy_gap + rear_wall + bay_clr + body / 2;   // [C]
// the deck height that a motor standing on a floor at height f sets (V1: f = toy_lift, measured from the table)
function deck_top_for(len, f) = f + len + deck_t;       // [C]
steps_rev_v1 = 360 / m17_step_deg * step_division;      // [C] step events per motor revolution, as wired
