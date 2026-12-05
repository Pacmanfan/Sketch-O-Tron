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
//      because the clamp jaws reach under the toy's back
//
// PRINTED PARTS ARE FROZEN (frozen_parts.json)
//   The owner has printed the main body (727cdae) and the clamp frames and
//   screws (464bdf8) and will not print them again. build.py check exports
//   them and fails if any of them differs from what was printed. Most values
//   below feed the body; a change that is meant for another part must leave
//   those three parts exactly as they are.

/* [Rendering] */
$fa = 6;     // [D] facet angle
$fs = 0.5;   // [D] facet size

/* [Etch A Sketch — reference model "uamo", Printables 153135; not a verified 33700; values tagged [V] were measured by the owner] */
eas_w            = 227.50;  // [R] body width
eas_h            = 186.00;  // [R] body depth on the table (bottom edge to top edge)
eas_t            = 29.00;   // [V] body thickness, excluding the knobs, from the lowest point of the back to the front face (the ridge under the back included): measured by the owner, about 29 (2026-11-26; first reading 29.5). The reference model gave 31.90
eas_corner_r     = 2.0;     // [R] corner radius in plan view
eas_ridge_h      = 2.5;     // [V] the back is not flat: a ridge runs around it, this high (owner, 2026-11-26). eas_t includes it
eas_ridge_w      = 1.0;     // [V] width of that ridge (owner)
eas_ridge_in     = 3.0;     // [V] the ridge is this far in from the toy's edge (owner; taken as the distance to its outer face)
knob_spacing     = 189.50;  // [V] knob centre to centre: measured by the owner several times, about 189.5 (2026-11-26). The reference model gave 190.38; before the measurement the model used 188.88, an estimate from the first body print
knob_y           = 18.56;   // [R] knob axis behind the bottom edge
knob_d           = 28.29;   // [R] knob outer diameter (two adapter designs use a 28.3 bore). Not measured, but the owner reports that the socket's fit on the knob (this diameter, knob_clr, knob_grip, the ribs) is fine on the printed gears (2026-11-28)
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
knob_floor_gap   = 2.0;     // [D] the socket ends this far above the toy's front face, whatever the knob's height (was knob_engage = 8 below the REFERENCE knob top: when the toy's thickness was corrected, every gear printed before had its socket 2.7 mm too high); the socket is open at the top, so a taller knob does not lift the attachment
knob_socket_ext  = 4.0;     // [D] the socket reaches this much further down than knob_floor_gap (owner, REQ-CHAT-20261204-002): the printed body does not sit flush on the toy's face, the gears ride higher with it, and the knob gears slipped on the knobs. The owner chose the full 4 mm knowing that, with the case flush, the socket would end knob_socket_ext - knob_floor_gap below the face and the gear would rub on the toy
knob_clr         = 0.25;    // [D] radial clearance of the socket on the knob
knob_grip        = 0.15;    // [D] radial interference of the grip ribs on the knob: 0.15 since REQ-CHAT-20261204-002 (the gears slipped at 0.10; the owner asked for a tighter grip). 0.15 had been too tight on an earlier test print
grip_rib_r       = 3.0;     // [D] radius of the rounded grip ribs (wide, shallow ribs that are part of the finger wall)
grip_rib_len     = 6.0;     // [D] length of a grip rib along the knob, including its lead-in
grip_lead        = 1.5;     // [D] length of the ramp at the entry of each grip rib
collet_wall      = 1.6;     // [D] finger wall thickness
collet_fingers   = 8;       // [D] number of fingers (and grip ribs)
collet_slot      = 1.2;     // [D] slot between fingers
collet_slot_len  = 6.55;    // [D] length of the slots between the fingers, from the socket's lower end: the same free finger length as on the gears the owner printed (04ffd5c..680a40e), whose grip on the knob is fine (owner, 2026-11-28). Above the slots the socket is a closed ring. (With the socket made deeper the slots had run 10.15 mm: fingers about five times softer, and a far weaker grip)
journal_d        = 38.0;    // [D] diameter of the sleeve on which the knob gear runs in the deck
journal_wall     = 1.8;     // [D] sleeve wall
journal_len      = 7.5;     // [D] length of the journal (deck plus collar)
journal_clr      = 0.4;     // [D] radial clearance of the deck bore around the knob gear's sleeve (was 0.25: the gear scraped on the owner's test print)
gear_sleeve_d    = 38.0;    // [D] outer diameter of the knob gear's sleeve. The printed body's bore is journal_d + 2 * journal_clr = 38.8 (frozen); if the owner's measurement of that bore differs, set this to the measured bore less 0.8 (0.4 radial)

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
// GEAR COVER, REVISION 4 (REQ-CHAT-20261130-001). Owner: the revision 3 cover does not clip in (it pulls straight
// off) and its legs are too thin and break. A leg that must bend to clip in is printed standing, so it bends across
// its print layers: a hook big enough to hold needs a leg that breaks (revision 2), a leg that does not break holds
// nothing (revision 3). Revision 4 bends nothing. Three thick, rigid legs drop through the deck's slots with the cover
// set cover_slide toward the toy; sliding it toward the user carries a hook on each leg under the deck; the shaft
// cap, pressed in round the pinion's hub, then stops it sliding back. It cannot be pulled off while the cap is in.
// The top is a dome, and the cover is printed upright (dome up). The printed body and its slots are unchanged.
cover_leg_clr    = 0.1;     // [D] gap between a leg and the slot's edges
cover_slide      = 1.45;    // [D] how far the cover slides: set back this far toward the toy (+Y) the legs drop through the slots, slid toward the user (-Y) the hooks are under the deck
cover_hook_t     = 2.0;     // [D] thickness of a hook (vertical)
cover_hook_play  = 0.1;     // [D] gap between a hook and the deck's underside
cover_lock_play  = 0.4;     // [D] radial gap between the cap's hollow and the pinion's hub: how far the locked cover can slide back
cover_wall       = 2.0;     // [D] wall thickness of the gear cover
cover_rim_round  = 1.0;     // [D] radius of the cover's outer bottom edge
cover_dome       = [24, 12]; // [D] the dome: inset from the outline over which it rises, and its height (a quarter ellipse); flat crown inside
cover_ceiling_gap = 2.2;    // [D] the flat ceiling inside stands this far above the gears (it is bridged when printed: room for some sag)
cover_shell      = 1.6;     // [D] least thickness of the dome over the ceiling
cover_inner_r    = 1.5;     // [D] inside corner between the wall and the ceiling
cover_lobe_r     = 15.0;    // [D] radius of the two lobes of the outline over the knob slots (they cover the slots; large, so the outline stays smooth)
cover_landing_flare = 4.0;  // [D] the landing the cap sits on rises from the dome with a 45 degree flare this wide
cap_h            = 11.0;    // [D] height of the shaft cap above its landing on the cover (the earlier caps: 11.4)
cap_dome_R       = 15.0;    // [D] radius of the sphere that forms the cap's top (a little flatter than a half sphere of the cap's radius)
cap_dome_blend   = 4.0;     // [D] radius of the round between the cylinder and that sphere: no edge
cap_hole_ch      = 1.0;     // [D] 45 degree countersink at the top of the cap opening in the cover; the cap's spigot flares into it, so the ledge under the cap (printed standing) overhangs only 1.1 mm
cap_spigot_len   = 3.5;     // [D] length of the cap's spigot below the landing (the first caps: 2)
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

/* [Clamps: compact printed screw clamps — docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md] */
print_material   = "ABS";   // [D] "PLA" or "ABS": selects the clearances of the printed thread and of the pressure foot's socket
toy_lift         = 8.0;     // [D] the jaws' upper face under the toy's ridge (and the motors' bottoms) above the table: the thickness of the clamp jaws
jaw_pad_gap      = 0.2;     // [D] the toy's ridge clears the jaw by this much: the toy bears on the pad, not on the ridge
jaw_pad_clr      = 2.8;     // [D] gap between the ridge's inner face and the foot of the pad's outer ramp. Was 0.6; now so large that, while the frame slides on, the toy is back down off the pad's ramp 3.0 mm before the frame is home, before the frame's key reaches the side rail (REQ-CHAT-20261128-001)
side_clr         = 0.75;    // [D] gap between a side guide surface and the toy's side (the toy's width is a reference value)
clamp_y          = 62.0;    // [D] position of the clamps along the toy's side (Y of the screw axes): behind the gear covers. Was 61: the lower knob has to clear the gear cover
clamp_axis_in    = 11.5;    // [D] screw axis inside the toy's side edge: the whole pressure foot is on the toy's front face, directly over the jaw's pad (was 10: the pad moved inward, see jaw_pad_clr)
jaw_reach        = 21.0;    // [D] how far a jaw reaches under the toy from its side edge (to under the far edge of the foot; was 20, the axis moved 1.5 mm inward)
frame_w          = 24.0;    // [D] FROZEN: the printed body's side rail was cut to this frame width (rail_low_y, rail_end). The clamp frame of REQ-CHAT-20261128-001 has its own extent: frame_y0, frame_y1
spine_t          = 13.0;    // [D] thickness of the frame's spine (the back of the C)
riser_h          = 10.0;    // [D] height of the riser: one solid block at the top of the frame with the thread cut into it. Thread engagement = riser_h less the two lead-ins. (Was 19.9: a 9 mm nut in a window between a 3.5 mm floor and a 7 mm top beam)
thread_boss_wall = 5.0;     // [D] riser: material around the thread on the side toward the toy
frame_fillet     = 1.5;     // [D] fillet radius of the inner corners of the frame, and rounding of its outer corners
jaw_fillet       = 6.5;     // [D] fillet radius where the jaw meets the spine (the highest bending stress of the frame)
frame_edge       = 0.8;     // [D] chamfer on the edges of the frame's two faces
thread_d         = 14.0;    // [D] screw thread: major diameter
thread_pitch     = 3.0;     // [D] screw thread: pitch (single start)
thread_depth     = 1.1;     // [D] screw thread: depth
thread_flank     = 45;      // [D] screw thread: angle of both flanks to the plane across the axis = the overhang when printed upright
thread_root_r    = 0.5;     // [D] screw thread: radius of the rounded root
thread_clr_pla   = 0.35;    // [D] radial clearance between the screw and the thread in the frame for PLA; tune with coupon_thread
thread_clr_abs   = 0.45;    // [D] the same for ABS (shrinks more)
thread_clr_lying = 0.10;    // [D] extra radial clearance of the thread in the frame, which is printed lying down (the top of a lying bore sags)
thread_lead_in   = 0.75;    // [D] depth of the lead-in chamfer at each end of the frame's thread
clamp_knob_d     = 30.0;    // [D] hand knob: diameter (was 36: the knob now sits below the top of the gear cover and must clear it in plan)
clamp_knob_h     = 8.0;    // [D] hand knob: height
clamp_knob_grooves = 8;     // [D] hand knob: number of finger grooves
clamp_knob_groove_r = 4.5;  // [D] hand knob: radius of a finger groove
foot_d           = 18.0;    // [D] pressure foot: diameter of the contact face
foot_floor       = 2.0;     // [D] pressure foot: thickness of the floor at its rim (was 2.5)
foot_dish        = 0.5;     // [D] pressure foot: depth of the dish in its floor that the screw's domed end sits in under load
foot_pitch       = 2.0;     // [D] foot's captive thread: pitch of the short LEFT-hand thread on the screw's head and in the foot (the side-entry clip it replaces let the foot fall off)
foot_depth       = 0.8;     // [D] foot's captive thread: depth
head_len         = 2.6;     // [D] length of the screw's head: domed end and its thread (at least one pitch, so the crest goes once round)
foot_nut_len     = 2.4;     // [D] length of the thread in the top of the foot (at least one pitch)
foot_play        = 0.4;     // [D] free travel of the head in the foot's chamber, between the loaded and the hanging position
foot_clr_pla     = 0.30;    // [D] clearance of the foot's socket around the screw's head and neck for PLA
foot_clr_abs     = 0.40;    // [D] the same for ABS
foot_back        = 3.0;     // [D] room between the tightened foot and the riser: how far the foot can be drawn back. The toy rises eas_ridge_h under it while a pad passes the ridge
head_dome_r      = 30.0;    // [D] radius of the domed end of the screw and of the dish in the foot
tip_neck_d       = 8.0;     // [D] diameter of the neck above the head
stop_reserve     = 2.0;     // [D] screw travel beyond the nominal tightened position before the knob meets the riser (travel stop; covers a thinner toy)
// FRAME KEYED INTO THE RAIL'S U (REQ-CHAT-20261128-001). The body's side rail has a U at each clamp:
// two posts (top rail_top_c) with the notch between them (rail_notch long, floor rail_notch_z below the toy's face).
// The frame's KEY fills the U along the toy's side and stands just above its floor; its SHOULDERS stand just above
// the posts; its SPINE lies against the rail's outer face. All of it covers only the outer key_reach of the rail.
spine_gap        = 0.2;     // [D] gap between the frame's spine and the outer face of the side rail
key_reach        = 2.5;     // [D] how far key and shoulders reach in over the rail from its outer face (the toy is down off the pad's ramp before the key gets there)
key_y_clr        = 0.15;    // [D] gap at each end of the U between the key and a post: how far the body can slide along the toy's side
key_z_clr        = 0.3;     // [D] gap between the key and the U's floor, and between the shoulders and the posts' tops: how far the body can lift at a clamp. A toy thicker than eas_t closes it by the difference (the body rides higher on its shoes)
key_lead         = 1.0;     // [D] 45 degree lead-in on the key's inner corners, so it finds the U as the frame slides on
key_corner_relief = 0.8;    // [D] radius of the relief cut into the frame's corner between shoulder and spine, where the rail's sharp outer top edge sits (a 1.5 mm fillet there collided with it)
frame_front_clr  = 0.15;    // [D] gap between the frame's front face and the rear tip of the ear (the deck around the gear cover)
frame_rear       = 13.0;    // [D] the frame's rear face behind the screw axis (its front face is set by the ear)
contact_edge     = 0.8;     // [D] chamfer on the edges of the shoes
guide_lip        = [3.5, 4.0, 30.0, 12.0]; // [D] side guide under each ear: [thickness, Y from, Y to, lower end Z]
rail_t           = 6.0;     // [D] thickness of the side rail that runs from each ear back to its clamp (side guide; the frame's shoulder sits over it)
rail_drop        = 12.0;    // [D] the side rail reaches this far below the toy's front face
rail_gap         = 0.3;     // [D] play between the side rail and the frame's shoulder above it, beyond the eas_ridge_h the body rises with the toy while a pad passes the ridge
clamp_force      = 150;     // [D] clamping force per side used in the strength checks, N (not measured)
strength_factor  = 1.5;     // [D] least ratio of material strength to frame stress at the firm-hand force that the checks accept (was 2; lowered at the owner's request for a thinner clamp, REQ-CHAT-20261126-004/-005)
hand_torque      = 1.5;     // [D] torque of a firm hand on the knob used in the strength checks, N m (not measured)
print_e          = [3000, 2000];  // [R] tensile modulus used in the estimates, MPa: PLA, ABS (typical data-sheet values, not measured on a print)
print_yield      = [50, 35];      // [R] yield strength along the layers, MPa: PLA, ABS (typical values)
print_z_strength = [20, 15];      // [R] strength across the layers, MPa: PLA, ABS (conservative typical values; depends strongly on the print)
clamp_state      = "clamped";// [D] view only: "clamped", "released" (screw backed off) or "off" (frame drawn clear of the toy)

/* [Electronics] */
tray_pitch       = 10.0;    // [D] pitch of the mounting-hole grid in the base plate

/* [Name label — REQ-CHAT-20261201-001: "Sketch-O-Tron" over "3000", glued to the front wall] */
label_option     = "racing";    // [D] the lettering the assembly shows: Racing Sans One, the owner's choice (REQ-CHAT-20261201-002); every option below is still exported as name_label_<key> and checked
label_len_max    = 100;     // [D] longest label wanted (owner: "approximately 100 mm"); each option is as long as fits, up to this
label_line2      = 0.8;     // [D] height of "3000" as a share of the height of "Sketch-O-Tron" above its baseline
label_back_t     = 1.2;     // [D] backing thickness = the first colour: change filament at this height (6 layers of 0.2)
label_letter_h   = 1.0;     // [D] the letters stand this far out of the backing (the second colour)
label_margin     = 1.2;     // [D] backing beyond the letters
label_join       = 2.0;     // [D] gaps narrower than twice this (between letters and between the lines) are filled by the backing: one piece
label_gap        = 1.2;     // [D] between the lowest point of "Sketch-O-Tron" and the top of "3000"
label_edge_r     = 0.8;     // [D] radius of the backing's rounded front edge
label_letter_r   = 0.2;     // [D] radius of the letters' rounded top edge
label_foot_ch    = 0.3;     // [D] 45 degree chamfer round the backing's bed face (the face glued to the wall)
label_clr        = 1.0;     // [D] gap kept to the microSD recess, the jack and switch nuts and the edges of the flat wall
// [key, title, font, size of line 1, X shift of line 1, size of line 2, X shift of line 2, line 2's baseline below line 1's,
//  line 1's baseline above the table]: written by hardware/cad/label_fit.py from the values above
label_options    = [        // [D]
    ["lobster", "Lobster", "Lobster", 9.818, -0.232, 7.751, -0.075, 9.574, 22.1],
    ["pacifico", "Pacifico", "Pacifico", 8.449, -0.064, 10.787, 0.060, 10.043, 22.3],
    ["oleo", "Oleo Script Bold", "Oleo Script:style=Bold", 10.517, -0.109, 8.553, 0.060, 9.809, 22.1],
    ["shrikhand", "Shrikhand", "Shrikhand", 8.790, 0.195, 7.710, -0.214, 8.500, 23.1],
    ["righteous", "Righteous", "Righteous", 10.338, 0.144, 8.397, -0.043, 9.700, 22.4],
    ["racing", "Racing Sans One", "Racing Sans One", 10.634, 0.259, 8.754, 0.061, 9.160, 22.7],
];

/* [View] */
explode          = 0;       // [D] 0 = assembled, 1 = exploded (assemblies only)
install_lift     = 0;       // [D] the attachment raised above its seated position (installation view)

// ---------------------------------------------------------------------------
// Computed values — do not edit
// ---------------------------------------------------------------------------
knob_x      = knob_spacing / 2;                         // [C]
z_back      = toy_lift + jaw_pad_gap;                   // [C] lowest point of the toy (its ridge)
jaw_pad_h   = eas_ridge_h + jaw_pad_gap;                // [C] height of the pad on each jaw: the toy's flat back lies on it
z_face      = z_back + eas_t;                           // [C] front face of the toy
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
cover_top   = gear_top + cover_ceiling_gap + cover_shell - dome_rise(cover_wall + cover_inner_r) + cover_dome[1];   // [C] crown of the gear cover's dome = the landing of the shaft cap
shaft_top   = deck_z + motor_boss_h + motor_shaft_len;  // [C] end of the motor shaft: the highest point of the hardware
cap_top     = cover_top + cap_h;                        // [C] top of the caps over the shaft ends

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
z_socket0   = z_face + knob_floor_gap - knob_socket_ext;   // [C] lower end of the socket (open at the top); below the modelled face when knob_socket_ext > knob_floor_gap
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
cap_hole_d  = pinion_hub_d + 4;                          // [C] opening in the gear cover for the pinion hub and shaft, which the cap's spigot plugs into
cap_spigot_r = cap_hole_d / 2 - press_clr;              // [C] the cap's spigot, pressed into that opening (as on the first caps)
cap_cyl_r   = cap_hole_d / 2 + skin;                    // [C] radius of the cap's body (as on the first caps: 26 mm), and of the landing it sits on
cap_sphere_z = cap_top - cap_dome_R;                    // [C] centre of the sphere of its top
cap_blend_z = cap_sphere_z + sqrt(pow(cap_dome_R - cap_dome_blend, 2) - pow(cap_cyl_r - cap_dome_blend, 2));   // [C] centre of the round between cylinder and sphere = where the straight cylinder ends
cap_bore_r  = pinion_hub_d / 2 + cover_lock_play;       // [C] the cap's hollow round the pinion's hub: its wall is the cover's lock
cap_bore_top = gear_top + pinion_hub_h + 0.5;           // [C] its straight part ends 0.5 mm above the hub: the cap also keeps the pinion (and through the herringbone the knob gear) down ...
cap_pocket_r = motor_shaft_d / 2 + 1.0;                 // [C] ... then a 45 degree roof, flat over the shaft end
cap_step_r  = pinion_hub_d / 2 - 0.4;                   // [C] the hollow's ceiling is flat out to here, over the hub's rim (the stop) ...
cap_pocket_top = cap_bore_top + cap_step_r - cap_pocket_r;   // [C] ... then a 45 degree roof to the flat over the shaft end
function slot_r(s) = s[4] < 0 ? [s[2] - skin - 0.2, s[2] + snap_barb + 0.3] : [s[2] - skin - snap_barb - 0.3, s[2] + 0.2];   // [C] the printed body's slot for a cover snap, radii [inner, outer] (frozen: snap_slot in access_panels.scad cuts it)
function slot_half(s) = (snap_w + 1.2) / 2 / s[2] * 180 / PI;   // [C] half the angle of a printed slot
// gear cover, revision 4: rigid legs, slide lock (REQ-CHAT-20261130-001)
// A leg's outline is what fits the printed slot both locked and set back by cover_slide: its sides inside the slot's
// ends in both places, its stem against the edge its hook goes under when locked and inside the slot set back, its
// hook under the deck when locked and inside the slot set back (access_panels.scad leg_2d). The knob slots see the
// slide at their angle: the hooks there reach about cover_slide x sin(angle) under the deck.
cover_hook_top = deck_z - cover_hook_play;              // [C] top face of a hook: under the deck
cover_tip_z = cover_hook_top - cover_hook_t;            // [C] lower end of the legs (the cover stands on them when printed)
cover_ceiling = gear_top + cover_ceiling_gap;           // [C] flat ceiling inside the cover
function dome_rise(d) = d >= cover_dome[0] ? cover_dome[1] : cover_dome[1] * sqrt(max(0, 1 - pow(1 - d / cover_dome[0], 2)));   // [C] the dome's height above the top of the wall, d mm in from the outline
cover_wall_top = cover_ceiling + cover_shell - dome_rise(cover_wall + cover_inner_r);   // [C] the outline's straight wall ends here and the dome starts
cover_lobe_c = r_cover_knob + 3 - 0.6 - cover_lobe_r;  // [C] centre of a knob lobe from the knob axis: 0.6 inside the printed deck's edge
cover_lug_r = lug_r + 1.3;                              // [C] radius of the cover's front lobe (the body's seat was cut for lug_r + 3)
base_posts  = [[-(x_c - 16), y_cav_front + 4], [x_c - 16, y_cav_front + 4], [-(x_c - 4), y_cav_rear - 4], [x_c - 4, y_cav_rear - 4]];   // [C] base plate screws

// Clamps (right side; the left is the same parts turned half a turn)
toy_side    = eas_w / 2;                                // [C] side edge of the toy
x_guide     = toy_side + side_clr;                      // [C] side guide surfaces
clamp_x     = toy_side - clamp_axis_in;                 // [C] screw axis
jaw_t       = toy_lift;                                 // [C] thickness of a jaw: the frame stands on the table, the toy lies on the jaw
jaw_in      = jaw_reach - clamp_axis_in;                // [C] jaw tip, inward from the screw axis
thread_clr  = print_material == "ABS" ? thread_clr_abs : thread_clr_pla;   // [C] radial clearance of the thread
foot_clr    = print_material == "ABS" ? foot_clr_abs : foot_clr_pla;       // [C] clearance of the foot's socket
thread_minor = thread_d - 2 * thread_depth;             // [C] root diameter of the screw
thread_engage = riser_h - 2 * thread_lead_in;             // [C] thread engagement length
tip_d       = thread_minor - 0.6;                       // [C] diameter of the screw's head (passes through the thread in the frame)
head_cone   = (tip_d - 2 * foot_depth - tip_neck_d) / 2;    // [C] height of the 45 degree cone between the head's thread root and the neck
foot_bore   = tip_d + 2 * foot_clr;                     // [C] foot: diameter of the chamber the head spins in (= the major diameter of its thread)
foot_minor  = tip_d - 2 * foot_depth + 2 * foot_clr;    // [C] foot: diameter over the crests of its thread (the neck passes through it)
z_foot_nut  = foot_floor - foot_dish + head_len + foot_play;   // [C] foot: lower end of its thread, above the contact face
foot_h      = z_foot_nut + foot_nut_len;                // [C] height of the foot
foot_hang   = foot_play - 0.05;                         // [C] the unloaded foot hangs this far below its loaded position: the head lifts off the dish until it is just under the thread
pad_x0      = eas_ridge_in + eas_ridge_w + jaw_pad_clr; // [C] jaw pad: foot of its outer ramp, in from the toy's side edge
pad_x1      = pad_x0 + jaw_pad_h;                       // [C] ... start of its flat top (45 degree ramp)
pad_x2      = jaw_reach - jaw_pad_h;                    // [C] ... end of its flat top (a 45 degree ramp down to the jaw's tip)
spine_in    = clamp_axis_in + side_clr + rail_t + spine_gap;   // [C] inner face of the spine, from the screw axis: against the side rail's outer face
// frame heights above the table (the frame stands on the table)
zf_arm0     = z_face + foot_h + foot_back;              // [C] underside of the riser: room for the foot and for drawing it back
zf_shoulder = zf_arm0;                                  // [C] underside of the frame's shoulder over the side rail (the riser's underside)
rail_top_c  = zf_shoulder - rail_gap - eas_ridge_h;     // [C] top of the side rail where the frame crosses it (lower than the deck there), so that the body can rise with the toy while a pad passes the ridge
rail_low_y  = clamp_y - frame_w / 2 - 1.0;              // [C] the rail is lowered behind this Y (the frame's front face, less 1 mm)
zf_top      = zf_arm0 + riser_h;                        // [C] top of the frame
rail_notch  = foot_d + 0.8;                             // [C] length of the notch in the side rail that the foot passes through when a clamp is drawn off
foot_room   = zf_arm0 - z_face - foot_h;                 // [C] room above the tightened foot: how far it can be drawn back
rail_notch_z = foot_room - 0.3 - 1.0 - eas_ridge_h;     // [C] floor of that notch above the toy's front face (negative: below it): 1 mm under the drawn-back foot while the body rides eas_ridge_h higher over a jaw's pad
rail_end    = clamp_y + frame_w / 2 + 4.0;              // [C] rear end of the side rail: 4 mm behind the frame, so that the piece behind the notch is sturdy
frame_x0    = -(thread_d / 2 + thread_clr + thread_boss_wall);   // [C] frame outline from the screw axis: inner end ...
//                  // [C] frame outline from the screw axis: inner end ...
frame_x1    = spine_in + spine_t;                       // [C] ... and outer face of the spine
// screw heights, from the end of the screw upward
z_tip_load  = z_face + foot_floor - foot_dish;          // [C] end of the screw above the table, tightened on the toy
z_neck1     = foot_h - foot_floor + foot_dish + 0.4;    // [C] upper end of the neck (above the foot's top in every position)
z_thread0   = z_neck1 + (tip_d - tip_neck_d) / 2 + 0.2; // [C] start of the thread
screw_len   = zf_top + stop_reserve - z_tip_load;       // [C] end of the screw to the underside of the knob
z_foot_back = zf_arm0 - 0.3 - foot_h;                   // [C] contact face of the foot drawn back against the riser
z_tip_back  = z_foot_back + foot_floor - foot_dish + foot_hang;   // [C] end of the screw then (the foot hangs on the head)
clamp_travel = z_tip_back - z_tip_load;                 // [C] screw travel from tightened to fully drawn back
clamp_top   = zf_top + stop_reserve + clamp_knob_h;     // [C] top of the knobs, tightened: the highest point of the attachment
clamp_slide = 45.0;                                     // [D] view only: how far a frame is drawn outward in the "off" state
// frame keyed into the rail's U
rail_in_x   = clamp_axis_in + side_clr;                 // [C] inner face of the side rail, from the screw axis
rail_out_x  = rail_in_x + rail_t;                       // [C] outer face of the side rail
key_x0      = rail_out_x - key_reach;                   // [C] inner face of the key and the shoulders
ear_tip_y   = knob_y + r_cover_knob + 3;                // [C] rear tip of the ear (the cover seat is the cover outline offset by 3)
frame_y0    = ear_tip_y + frame_front_clr - clamp_y;    // [C] front face of the frame, from the screw axis (negative)
frame_y1    = frame_rear;                               // [C] rear face of the frame, from the screw axis
frame_wy    = frame_y1 - frame_y0;                      // [C] width of the frame along the toy's side
u_floor_z   = z_face + rail_notch_z;                    // [C] floor of the rail's U above the table
key_z0      = u_floor_z + key_z_clr;                    // [C] underside of the key
shoulder_z0 = rail_top_c + key_z_clr;                   // [C] underside of the shoulders over the posts
key_y0      = -rail_notch / 2 + key_y_clr;              // [C] front face of the key, from the screw axis
key_y1      = rail_notch / 2 - key_y_clr;               // [C] rear face of the key
function ride_lift(s) = max(0, min(jaw_pad_h, s + eas_ridge_in + eas_ridge_w - pad_x0) - jaw_pad_gap);   // [C] how far the toy (and the body on it) stand raised when the frame is s mm short of home
s_down      = pad_x0 - eas_ridge_in - eas_ridge_w + jaw_pad_gap;   // [C] the toy is down on the jaw for the last s_down of the frame's travel

// Main body revision 3: CONCEPT (REQ-CHAT-20261203-013, modules/main_body_r3.scad). The outside of the next body
// (atomic-age: smooth curves, rounded edges); every interface with another part stays as in revision 2.
$body_rev     = 2;       // [D] the body the assembly shows: 2 (printed, frozen) or 3 (concept; the r3_ views set it)
r3_nose       = 12.0;    // [D] the new front face is this far in front of the old one (the hood's depth)
r3_hood_h     = 14.0;    // [D] height of the hood's elliptical roll from the front face to the deck (the label stays on the flat below)
r3_corner     = [48, 16];// [D] the front corners in plan: an ellipse [along X, along Y] at the belt line, sweeping the front into the sides
r3_flare      = 3.0;     // [D] the sides bulge this far at the belt line (flush with the gear covers at the deck)
r3_belt       = 18.0;    // [D] height of the belt line
r3_top_r      = 1.0;     // [D] roll of the sides' top edge (under the gear covers' rim)
r3_bottom_r   = 3.0;     // [D] roll of the bottom edges at the sides and the rear
r3_bottom_f   = 6.0;     // [D] roll of the front's bottom edge (the nose tucks under)
r3_spear      = [38, 31, 2.4, 1.3];   // [D] the side spear (a rounded bead): height at the rear, at its front tip, bead radius, how far it stands out
r3_louvres    = [11, 17, 23, 3.2];    // [D] the speed-line louvres in the motor pockets' sides: three heights, slot width
r3_wall       = 2.4;     // [D] wall of the shell; = wall, so the jack and switch see the same panel thickness
r3_floor      = 2.0;     // [D] floor closing the hollow nose below
r3_post_d     = 9.0;     // [D] base plate posts (heat-set inserts)
r3_insert_len = 5.7;     // [P] M3 heat-set insert length (M3 x 5.7 is common; check the insert's data); hole insert_hole_d
r3_body_clear_d = 16.0;  // [D] clearance in the inner wall for the jack's and switch's bodies
r3_sd_scoop   = [26, 9]; // [D] the microSD scoop in the hood [width, height]

// Colours of the previews (preview only: the owner chooses the filaments). Two looks
// (REQ-CHAT-20261203-007):
//   "parts" - each printed part in a colour of its own, so the parts can be told apart:
//             the CAD previews (exports/previews/) and the build guide;
//   "owner" - the device in the owner's colours: the body, clamps and gears in the toy's
//             red, the gear covers and pinion caps silver, the name label black letters
//             on the same red: the user manual (docs/manual/build_manual.py).
look      = "parts";     // [D] "parts" or "owner"  (build.py views -D 'look="owner"')
// The parts look; the section views (clamp_section, clamp_key) use it in both looks,
// because they cut through the body and the three clamp parts, which all touch, and
// one colour would merge them (hardware/cad/documentation/clamp_system.md describes them so).
p_frame   = "#5b7fa6";   // [D] blue-grey
p_screw   = "#d9534f";   // [D] red
p_foot    = "#3f9d6b";   // [D] green
p_body    = "#6f8fb3";   // [D] light blue
$section  = false;       // [D] true inside a section view
c_red     = "#d42a20";   // [D] the toy's red (components/etch_reference.scad)
owner_look = look == "owner";                           // [C]
c_frame   = owner_look ? c_red : p_frame;               // [C]
c_screw   = owner_look ? c_red : p_screw;               // [C]
c_foot    = owner_look ? c_red : p_foot;                // [C]
c_body    = owner_look ? c_red : p_body;                // [C]
c_cover   = owner_look ? "#c3c7cc" : "#4f6f94";         // [D] silver in the owner's look
c_gear    = owner_look ? c_red : "#f2a33a";             // [D]
c_pinion  = owner_look ? c_red : "#ffd166";             // [D]
c_base    = "#d6dee7";                                  // [D]
c_label_back = owner_look ? c_red : "#f4ead5";          // [D]
c_label_text = owner_look ? "#141414" : "#c8102e";      // [D] black in the owner's look
