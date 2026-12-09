// Sketch-O-Tron V2 mechanical redesign — central configuration. CONCEPT MODEL ON ASSUMED VALUES.
// Specification: docs/PHYSICAL_DESIGN_SPEC_V2.md (the owner's brief, verbatim). Requirement: SOT-MECH-011.
// Requests: REQ-CHAT-20261205-023 (audit, skeleton), REQ-CHAT-20261207-002 (the concept model),
// REQ-CHAT-20261208-001 (the concept redrawn on the owned motors, with a heavier kickstand),
// REQ-CHAT-20261208-003 (the parts made printable on the owner's X1C in PLA, gauges first),
// REQ-CHAT-20261209-001 (printed thumb knobs on the hood, the owner's magnets, an insert for every M3 screw).
//
// What this file is: the shared parameters of V2: its reference geometry, its layout study and, since
// 2026-12-07, the complete concept model (assembly_v2.scad). The owner then asked for the whole design and
// rendered views, with every value recorded before kept and every missing one filled by a stated assumption
// ("Use the measurements from before. make assumptions"). Those values carry the tag [A] and are listed in
// documentation/assumptions_v2.md with the measurement that replaces each.
// Printing (since 2026-12-09, the owner's decision): every part is printable (build_v2.py print), but the
// parts rest on [A] values: the gauges (lib/gauges_v2.scad) check them on the real toy, motor and display
// board first, and their readings come here before the large parts are printed
// (documentation/print_guide_v2.md).
// V1 (hardware/cad/) is the current, printed design. Nothing here changes it.
//
// STATUS TAGS (every parameter line carries one; build_v2.py check enforces it)
//   [V] verified    measured on the physical part by the owner
//   [R] reference   from a named third-party model, drawing or datasheet; NOT checked against the physical part
//   [P] placeholder provisional; must be replaced by a measurement before anything is designed to fit it
//   [A] assumed     a missing measurement filled in for the concept model by the owner's instruction of
//                   2026-12-07; listed in documentation/assumptions_v2.md with the measurement (M-..) that
//                   replaces it. Nothing may be printed to fit an [A] value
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
window_y0        = 45.0;    // [A] = V1 eas_screen_y0  assumed (A-01, M-A5: the value of before is kept; sets the hood's rear edge and the largest knob gear)
window_margin_x  = 30.0;    // [A] = V1 eas_screen_margin_x  assumed (A-01, M-A5)
window_h         = 115.0;   // [A] = V1 eas_screen_h  assumed (A-01, M-A5)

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
cyd_pcb_t        = 1.6;     // [A] = V1 cyd_pcb_t  assumed (A-08, M-E4)
cyd_hole_dx      = 78.0;    // [R] = V1 cyd_hole_dx
cyd_hole_dy      = 42.0;    // [R] = V1 cyd_hole_dy
cyd_hole_d       = 3.2;     // [R] = V1 cyd_hole_d
cyd_lcd_l        = 69.2;    // [R] = V1 cyd_lcd_l
cyd_lcd_w        = 50.0;    // [R] = V1 cyd_lcd_w
cyd_lcd_h        = 3.5;     // [R] = V1 cyd_lcd_h
cyd_back_h       = 7.0;     // [A] = V1 cyd_back_h  assumed (A-08, M-E4: tallest part on the back)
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
switch_nut_d     = 16.0;    // [A] = V1 switch_nut_d  assumed (A-10, M-F1: its nut or collar)
jack_thread_d    = 11.0;    // [V] = V1 jack_thread_d  barrel jack, panel hole
jack_body_len    = 25.0;    // [V] = V1 jack_body_len  depth needed behind the panel
jack_nut_af      = 14.0;    // [A] = V1 jack_nut_af  assumed (A-10, M-F2: its nut across flats)

/* [V2 concept model: the motor and gear pair it is drawn with] */
// The owner's decision of 2026-12-08: "the same motors that we're using now - the nema 17 size instead of the
// smaller 14 ones". The concept is drawn with the OWNED motor as measured; its shaft is not shortened.
// A NEMA 14 fits the same bay on a carrier of its own (smaller body, same axis, same pinion).
mot_body         = m17_body;       // [D] the motor drawn: the owned motor's body ([V] above)
mot_len          = m17_len;        // [D] its length ([V])
mot_boss_d       = m17_boss_d;     // [D] its boss ([V])
mot_boss_h       = m17_boss_h;     // [D]
mot_shaft_d      = m17_shaft_d;    // [D] its shaft ([V])
mot_shaft_len    = m17_boss_h + m17_shaft_len;  // [C] shaft end above the mounting face: boss and shaft as measured (22), NOT shortened
mot_hole_pitch   = m17_hole_pitch; // [D] its mounting holes: the NEMA 17 value, [P] above (never measured: M-C5)
z_pinion_v2      = 37;      // [D] pinion teeth: the fewest that put the owned motor's body in front of the toy (centre distance 43 >= 42.74, gear_calculations.md sections 3 and 7)
z_knob_v2        = 49;      // [D] knob gear teeth: as V1, so the knob gear keeps its size and its place against the window
gear_helix_v2    = 0;       // [D] SPUR teeth (V1: 25 degree herringbone). The knob gear now sits on the knob alone and the pinion on the motor: two height datums. A herringbone pair would force them to one height and lift the gear off the knob; spur teeth let the toy with its gears drop in from above and a motor leave from below
gear_w_knob      = 7.0;     // [D] face width of the knob gear (= V1's gear_w)
gear_w_pinion    = 8.0;     // [D] face width of the pinion: 1 mm wider, so 0.5 mm of height error either way keeps the full face in mesh
pinion_hub_d     = 18.0;    // [D] = V1 pinion_hub_d  the pinion's hub under its teeth: it takes the short insert of the M3 set screw that bears on the shaft's flat
gear_face_gap    = 1.5;     // [D] underside of the knob gear above the toy's face
knob_clr_v2      = 0.25;    // [D] radial clearance of the socket on the knob: V1's knob_clr, the fit the owner reports as good
hub_r            = 18.0;    // [D] radius of the knob gear's hub and cap ("hubcap") that shows through the hood
hub_top          = 6.1;     // [D] top of the cap above the knob's top (the cap's roof and its dome)

/* [V2 concept model: plan outline of the body] */
body_half_w      = 125.0;   // [D] half the overall width (250 mm: fits a 256 mm bed, A-12)
plan_side_y0     = -64.3;   // [D] the straight side runs forward to here: room for the side panels forward of the motors (6.8 further than with the NEMA 14: the owned motor's front face is that much further forward)
plan_corner_r    = 15.0;    // [D] plan radius of the front corners
plan_bow_r       = 1100;    // [D] radius of the bowed front
plan_rear_y      = 70;      // [D] rear of the untrimmed surface (cut back to the collar's rear edge)
collar_end_gap   = 1.5;     // [D] the hood and the side walls stop this far in front of the drawing window
collar_corner_r  = 6.0;     // [D] plan radius of the side walls' rear corners
hood_seam_y      = -8.0;    // [D] the removable hood ends here; forward of it the top is fixed (in front of the knob gears' teeth)

/* [V2 concept model: side profile] */
belt_gap         = 0.5;     // [D] the chassis side walls end this far above the toy's face: the beltline (widest contour, seam and trim)
belt_z_nose      = 11.5;    // [D] beltline height at the nose
belt_drop        = 5.0;     // [D] in front of the toy the beltline runs parallel to the dash, this far below it: the top's shell (wall) stays above it everywhere
belt_knee        = 3.0;     // [D] rounding of the beltline's knee where it leaves the level
belly_step       = [-1.5, 7.5]; // [D] the underside steps up from the console's belly to the bottom plate between these lines (behind the motors)
belly_z          = -10.7;   // [D] underside of the console between the motor pods (the depth the electronics need; as the first concept)
pan_t            = 2.4;     // [D] the motor cartridge's pan under the motor: it closes the pod, flush with the pod's underside
pan_tab          = 8.4;     // [D] how far the pan's four ears reach out front and rear: a countersunk M3 screw in each, into a heat-set insert in the pod's end wall
pod_wall         = 6.0;     // [D] side walls of the pods the motors hang in, under the console
pod_end          = [14.0, 12.0]; // [D] their front and rear walls (they take the pan's screws and their inserts): thickness at the front, at the rear
pod_r            = 8.0;     // [D] their corner radius in plan; at the front also the radius of the bottom edge (a rounded prow)
pod_edge_r       = 3.0;     // [D] radius of their bottom edge at the sides and the rear
plate_t          = 3.5;     // [D] bottom plate under the toy
tongue_y         = 95;      // [D] the bottom plate runs this far back under the toy (support, and the sill that carries the kickstand); the upper parts stop at the window
foot_h           = 1.5;     // [D] stick-on feet under the pods and the sill
dash_y0          = -72.8;   // [D] the dash plane passes through (dash_y0, dash_z0) ... (6.8 further forward, with the motors' front faces; it levels at the crest 6 mm in front of the hood's seam)
dash_z0          = 19.0;    // [D]
dash_angle       = 18.0;    // [D] ... rising toward the toy at this angle: the screen's tilt toward the user. It meets the hood's level top at the seam
crest_blend      = 2.0;     // [D] rounding where the dash plane meets the level top (clear of the display's frame)
crest_z          = 38.0;    // [D] top of the hood between the gear housings: 9 mm above the toy's face (V1's deck: 11.55, its covers 28.7)
pont_z           = 42.5;    // [D] top of the gear housings ("fenders"): 13.5 mm above the face
pont_edge_r      = 5.0;     // [D] radius of their top edge
lip_h            = 0.6;     // [D] thickness of the hood's rear lip where it meets the face
hood_gap         = 1.0;     // [A] hood underside above the toy's face: a felt strip 1.2 mm thick pressed to 1.0 (A-04: the face in front of the window is flat and may be pressed lightly, M-A3, M-A9, M-A12)
roll_top         = 7.0;     // [D] width of the rounded shoulder above the beltline
roll_top_nose    = 10.0;    // [D] the same at the nose
roll_bot         = 8.0;     // [D] width of the tuck under the beltline
roll_bot_nose    = 12.0;    // [D] the same at the nose
roll_rear        = 12.0;    // [D] depth of the hood's rounded rear lip between the gear housings

/* [V2 concept model: toy nest and locks] */
nest_clr_side    = 0.5;     // [A] side wall to the toy's side (A-02: sides vertical, width as the reference model, M-A1, M-A4)
nest_rib_h       = 2.2;     // [D] locating ribs inside the toy's ridge: lower than the ridge (2.5 [V])
nest_rib_w       = 2.0;     // [D]
nest_rib_clr     = 0.4;     // [A] rib to the ridge's inner face (A-03: the ridge runs all the way round, M-A10)
lock_y           = 36.0;    // [D] the hood's two thumb screws, one in each side wall beside the toy, in line with the rear felt strip (1.5 in front of its middle, so that the knob's counterbore keeps 1.2 mm to the side wall's rear end): Y ...
lock_z           = 21.0;    // [D] ... and Z (under the beltline)
lock_knob        = [12.0, 5.4]; // [D] the printed thumb knob on each of them (the owner, 2026-12-09: printed, on an M3 cap screw): diameter over its ten lobes, height
lock_sink        = 1.3;     // [D] the knob stands this far down in its counterbore in the side wall (the side curves: at the knob's lowest point the counterbore is 0.4 deep)
lock_lug         = [5.0, 8.0, 15.5]; // [D] the hood's rear lug that drops into the side wall: thickness (it takes the short insert the knob's screw goes into), width along Y, depth below the beltline
front_lug_y      = 1.5;     // [D] the hood's front lugs (they only locate it, in front of the knob gears' teeth): Y ...
front_lug        = [3.0, 5.0, 10.0]; // [D] ... thickness, width along Y, depth below the beltline
hood_felt_y      = 34.0;    // [D] front edge of the felt strip under the hood: one strip, in line with the fasteners, so that the clamping force tips nothing
hood_felt        = [124.0, 7.0]; // [D] its length across the toy and its width
hood_beam_y      = 8.0;     // [D] the hood is a shell from its front beam (to here) back to the beam that carries the felt
hatch_half_w     = 55.0;    // [D] electronics hatch in the belly: half width ...
hatch_y          = [-41, -7]; // [D] ... and its extent
hatch_ear        = [7.0, 16.0, 1.4]; // [D] the hatch's two screw ears at its ends, in pockets in the belly: length beyond the opening, width, thickness
dash_screw_x     = 62.0;    // [D] the dash's two screws through the hood ledge into posts on the console floor, hidden under the hood: X ...
dash_screw_y     = -6.0;    // [D] ... and Y
nose_magnet_x    = 62.0;    // [D] the two pairs of magnets that hold the dash's nose on the chassis (stand_magnet size): X
trim_seat        = 0.4;     // [D] the screen frame, the badge and the beltline bead sit this deep in seats in the body
belt_trim_t      = [2.6, 1.2]; // [D] the beltline bead: its height, and how far it stands proud of the body

/* [V2 concept model: electronics, connectors] */
cyd_yc           = -46.8;   // [D] centre of the CYD on the dash plane (moved forward with the nose, so that the card's recess stays as short)
cyd_recess       = 0.8;     // [D] the LCD's top below the dash surface
cyd_window       = [59.5, 45.0]; // [A] opening over the display (the 2.8 inch panel's active area 57.6 x 43.2 and a margin; A-08, M-E4)
sd_card_out      = 2.5;     // [A] a latched microSD card stands this far past the board's edge (A-09, M-E3)
usb_plug         = [10, 16, 7];  // [A] right-angle micro-USB plug at the CYD: how far it stands past the board's end, its width along that end, its thickness (A-07, M-E1, M-E2)
usb_cable_d      = 3.5;     // [A] the internal extension's cable (A-07)
usb_panel        = [12.0, 6.5]; // [A] opening of the USB panel socket in the left cove: long side, short side (A-07)
usb_socket       = [9.0, 14.0, 18.0]; // [A] its body behind the wall: across the short side, across the long side, depth (A-07)
cove_c           = [-55.3, 8.0]; // [D] the side coves' rear centre, Y and Z: the power button on the left, the barrel jack on the right. Forward of the motors: the deep bodies clear the motor cartridges
cove_r           = 9.0;     // [D] half the coves' height: the button's collar with a margin, under the beltline's trim
cove_len         = 12.0;    // [D] between a cove's end centres. It runs forward and down, parallel to the beltline
usb_at           = 12.4;    // [D] the USB socket's centre, this far forward of the button's along the left cove: immediately next to it
sd_mouth         = [34.0, 9.0]; // [D] the card's recess in the chin: width, height. It runs from the board's front edge out through the chin, under the trim
sd_mouth_drop    = 10.5;    // [D] its centre line below the dash plane (the card lies in its upper part)
sd_wall          = 1.6;     // [D] wall of the recess
cove_floor_in    = 5.0;     // [D] the coves' flat floor lies this far inside the widest contour: the button stands in the recess, not out of the body
button_out       = 3.0;     // [A] the button stands this far out of its collar (A-10, M-F1)
jack_plug        = [10.0, 25.0]; // [A] the adapter's plug: diameter, length outside (A-10, M-F2)
mod_a4988        = [20.3, 15.3, 15.0]; // [A] A4988 carrier with its heat sink (typical, A-11, M-F3)
mod_mcp          = [26.0, 17.0, 9.0];  // [A] MCP23017 module (typical, A-11)
mod_lm2596       = [43.2, 21.0, 14.0]; // [A] LM2596 module (typical, A-11)

/* [V2 concept model: kickstand] */
// Owner, 2026-12-08: "the kickstand needs to be thicker and sturdier. It also needs a way to ensure it doesn't
// swing too wide open." A solid panel on one steel pin through three knuckles; behind the hinge the panel
// has a tail that meets a rib under the bottom plate over its whole width: the opening limit.
stand_len        = 132.0;   // [D] hinge axis to the axis of the foot edge
stand_w          = 127.0;   // [D] width of the panel: it lies between the motor pods
stand_t          = 11.0;    // [D] its thickness (the first concept's arms were 10 x 6)
stand_pin_d      = 4.0;     // [D] hinge pin: one steel rod through both cheeks of the sill, the centre knuckle and the panel
stand_knuckle_w  = 12.0;    // [D] width of the centre knuckle, which hangs from the stop rib into a notch of the panel
stand_tail       = 11.5;    // [D] the tail behind the hinge: its top face is the stop face
stand_tail_tip   = 3.0;     // [D] thickness of the tail at its end
stand_rib_len    = 16.0;    // [D] the stop rib under the bottom plate reaches this far forward of the hinge
stand_stop_clr   = 0.15;    // [D] in the model the tail stays this far off the rib at stand_open; the stop closes about 1 degree later
stand_open       = 55.0;    // [A] opening angle at the hard stop: gives the display angle the model reports (A-13: the angle wanted is the owner's, M-G1)
stand_grip       = 0.3;     // [D] the rubber sleeve on the foot edge stands this far out of the panel
// The magnets are the owner's (2026-12-09: "I have some already", measured 7.93 x 1.7, 5.9 x 3 and 9.95 x 1.75;
// "choose a size that fits"). The 7.93 one is the size drawn before; the stop's tail is too short for it.
stand_magnet     = [7.93, 1.7]; // [V] magnets that hold the panel stowed (in the panel and in the console's floor) and the dash's nose: diameter, thickness
stop_magnet      = [5.9, 3.0]; // [V] magnets that hold it open (in the tail and in the stop rib)
magnet_clr       = 0.1;     // [D] a magnet's pocket is this much larger than the magnet, per side (glued in)
stand_magnet_at  = [40.0, 126.5]; // [D] the stowed pair: X either side, distance from the hinge
cheek_x          = [64.5, 86.0];  // [D] the sill's two cheeks beside the panel: from, to (X)
cheek_y0         = 66.0;    // [D] ... and their front
chin_r           = 4.0;     // [D] radius of the two dome feet on the chin
toy_mass         = 0.50;    // [A] kg, for the stand's balance (A-13, M-A11)
machine_mass     = 1.15;    // [A] kg without the toy, estimated from the parts with two motors of 0.28 kg (A-13, M-G2)

/* [V2 concept model: colours of the pictures (a proposal; any pair of filaments)] */
c_upper   = "#38b6ad";   // [D] dash, hood and gear housings: turquoise
c_lower   = "#f1e7cf";   // [D] chassis: ivory
c_stand   = "#38b6ad";   // [D] kickstand panel: the upper colour, so that it reads as one part under the ivory body
c_chrome  = "#d5dade";   // [D] trim, bezels, fastener heads (bright silver filament or paint)
c_cap     = "#f6efe0";   // [D] hubcaps
c_accent  = "#c8102e";   // [D] indicator dots, button
c_dark    = "#23262b";   // [D]
c_steel   = "#9aa3ab";   // [D]
c_pcb     = "#1f6f3a";   // [D]
c_screen  = "#101820";   // [D]
c_motor   = "#3a3f46";   // [D]
c_gear    = "#f2a33a";   // [D]
c_pinion  = "#ffd166";   // [D]
c_carrier = "#8792a0";   // [D] motor carriers and the pans that close the pods
c_felt    = "#6d6a75";   // [D]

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

/* [Printing: the owner's printer, material and fits (REQ-CHAT-20261208-003)] */
// The owner, 2026-12-08: a Bambu Lab X1C without AMS, PLA for every part. The large shells (chassis, dash,
// hood) are printed the right way up with tree supports from the build plate on their hidden faces only.
bed_size         = [256, 256, 256]; // [R] Bambu Lab X1C build volume (manufacturer's data; the owner's printer)
bed_margin       = 2.0;     // [D] a part keeps this far inside the build volume on each side
print_layer      = 0.2;     // [D] layer height the parts are designed for
overhang_max     = 45;      // [D] steepest overhang from the vertical that prints without support
bridge_max       = 30;      // [D] longest flat span the X1C bridges in PLA with its part cooling (hidden faces only: the knob gear's socket roof, under the knob, is the longest)
fit_clr          = 0.25;    // [D] = V1 fit_clr  sliding fit between printed parts, per side
press_clr        = 0.10;    // [D] = V1 press_clr  press fit, per side
insert_hole_d    = 4.0;     // [P] = V1 insert_hole_d  hole for an M3 heat-set insert (typical 4.6 mm insert; M-H2)
insert_len       = 5.7;     // [P] = V1 r3_insert_len  M3 heat-set insert length (M-H2)
m3_clear_d       = 3.4;     // [D] M3 clearance hole
m3_head_d        = 6.0;     // [D] M3 cap or pan head, with clearance
motor_shaft_flat = 0.5;     // [D] = V1 motor_shaft_flat  the flat ground on each motor shaft (the printed V1 pinions are keyed to it)
shaft_flat_len   = 12.0;    // [D] = V1 shaft_flat_len  its length from the shaft's end: the pinion's bore is keyed only there
cyd_insert_len   = 3.0;     // [P] = V1 cyd_insert_len  SHORT M3 heat-set insert (display board posts, the hood's lugs, the pinions' set screws; M-H2)
// Every M3 screw into a printed part goes into a heat-set insert (the owner, 2026-12-09: "ensure that all posts
// requireing a m3 screw have a matching threaded insert area"); none cuts its own thread. lib/parts_v2.scad
// lists them (fasteners()); build_v2.py check proves each hole, its wall and the screw's reach.
insert_wall      = 2.0;     // [D] least printed material round an insert's hole
insert_engage    = 0.66;    // [D] a screw reaches at least this share of its insert's length
felt_t           = 1.2;     // [D] the felt strip under the hood, as bought (pressed to hood_gap)

/* [Printing: the gauges printed before the parts] */
// The owner chose "gauges first": quick prints that check the assumed values on the real toy and motor
// before the large parts are printed (documentation/print_guide_v2.md).
gauge_t          = 2.4;     // [D] the toy gauge's plate
gauge_y          = [-9, 60]; // [D] its extent from the toy's front edge (as assumed)
gauge_half_w     = 124.0;   // [D] half its width: past both sides of the toy
gauge_slot_w     = 4.0;     // [D] width of a reading slot
gauge_tick       = [0.45, 0.6]; // [D] engraved tick: width, depth (1 mm apart)
gauge_text       = 2.4;     // [D] height of the engraved numbers
gauge_font       = "Liberation Sans:style=Bold";   // [D]
gauge_wall_h     = 6.0;     // [D] the motor gauge's corner walls round the motor's body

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

// --- the concept model's derived values
cd_v2        = gear_module * (z_pinion_v2 + z_knob_v2) / 2;   // [C] centre distance of the V2 pair (43)
motor_y      = knob_y - cd_v2;                           // [C] motor axis: straight in front of its knob
motor_front_y = motor_y - mot_body / 2;                  // [C] the motors' front faces
gear_z0      = z_face + gear_face_gap;                   // [C] underside of the knob gear
gear_z1      = gear_z0 + gear_w_knob;                    // [C]
pinion_z0    = gear_z0 - (gear_w_pinion - gear_w_knob) / 2;  // [C]
pinion_z1    = pinion_z0 + gear_w_pinion;                // [C]
shaft_top    = pont_z - wall - 0.6;                      // [C] the shaft runs through the pinion and ends just under the gear housing's roof: the motor hangs as high as the housing allows
motor_face_z = shaft_top - mot_shaft_len;                // [C] the motor's mounting face
motor_bot_z  = motor_face_z - mot_len;                   // [C] the motor's bottom
pod_z        = motor_bot_z - 0.3 - pan_t;                // [C] underside of the motor pods: flush with the cartridges' pans
table_z      = pod_z - foot_h;                           // [C] the table, with the machine flat
belt_z       = z_face + belt_gap;                        // [C] beltline height beside the toy
collar_rear_y = window_y0 - collar_end_gap;              // [C] rear edge of the hood and of the side walls
plan_bow_cy  = plan_side_y0 + sqrt(pow(plan_bow_r - plan_corner_r, 2) - pow(body_half_w - plan_corner_r, 2));   // [C] centre of the front bow
nose_y       = plan_bow_cy - plan_bow_r;                 // [C] the nose (front centre)
pont_r_knob  = tip_r(gear_module, z_knob_v2) + gear_clear + skin;     // [C] gear housing round the knob gear (28.5): inside the window corner
pont_r_pin   = tip_r(gear_module, z_pinion_v2) + gear_clear + wall;   // [C] ... and round the pinion (the motor's top is below the beltline, inside the chassis)
hood_under_z = z_face + hood_gap;                        // [C] underside of the hood over the toy's face
hub_top_z    = z_knob_top + hub_top;                     // [C] top of the hubcaps
hinge_y      = tongue_y - 15;                            // [C] kickstand hinge axis: in the sill under the rear of the bottom plate
hinge_z      = pod_z + stand_t / 2;                      // [C] ... at the height that lays the stowed panel flush with the pods' undersides
