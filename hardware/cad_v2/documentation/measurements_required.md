# V2: measurements and physical tests required

SOT-MECH-011. The brief says: "Do not guess missing measurements. Mark them as measurements
required and identify how they should be obtained." Until 2026-12-09 V2 printed nothing that
rests on any of these; since then the owner's decision is gauges first (status of 2026-12-09
below): the gauges check the first of them before the parts are printed. The ids (M-A1 …) are used in `audit_v1_baseline.md`,
`layout_options.md`, `motor_comparison.md` and `assumptions_v2.md`.

**Status, 2026-12-07.** None of these has been reported yet. By the owner's instruction the
concept model (`concept_v2.md`) fills the missing ones with assumptions, each listed in
`assumptions_v2.md` beside the measurement here that replaces it. That list also says which
three to take first: the knob torque (M-B1 to M-B4), the window (M-A5), the knob axes (M-A6).

**Status, 2026-12-08.** The owner decided that V2 uses the owned motors (REQ-CHAT-20261208-001).
The knob torque (M-B) therefore no longer decides which motor: it gives the margin of a motor
that already draws. The first to take are now the window (M-A5), the knob axes (M-A6) and the
owned motor's mounting holes (M-C5: the model uses the NEMA 17 pitch, never measured).

**Status, 2026-12-09.** The owner chose to make the parts printable now and to check the
assumed values with gauges first (REQ-CHAT-20261208-003). Three gauges in the print set
(`print_guide_v2.md`, section 1) take the first measurements without a caliper:
`V2_gauge_toy.stl` reads M-A6 (EDGE: the front edge from the knob axes), M-A5 (WINDOW and
W-SIDE: the window's near and side edges), M-A1 (SIDE: the toy's sides) and shows M-A7 (does it
drop over the knobs and lie flat); `V2_gauge_motor.stl` checks M-C5 (the hole square: four M3
screws start) and M-C6 (the boss) and the pinion's fit on the shaft's flat, and tries the
owner's inserts in their holes, one long and one short (part of M-H2);
`V2_gauge_display.stl` checks the opening over the screen (A-08, part of M-E4). A gauge's
reading is reported like any other value (below); where it says only "fits" or "does not
fit", that is reported as such and the value stays [A] until measured. The owner measured
the magnets on hand on 2026-12-09 (Ø 7.93 × 1.7, Ø 5.9 × 3, Ø 9.95 × 1.75, REQ-CHAT-20261209-001);
the model uses the first two ([V] in `config_v2.scad`).

**How to report a value.** Give the number, the tool, how many readings and the date. It goes
into `hardware/cad_v2/config_v2.scad` with the tag [V]. Where V1 holds the same value
(`= V1 …`), it goes into `hardware/cad/config.scad` too: the V2 check fails while the two
differ.

**Tools assumed.**

* digital calipers: 150 mm, and 300 mm for the toy's width, or a steel rule with two square
  blocks;
* a set of feeler gauges;
* a digital luggage or spring scale (0–5 kg, 10 g steps) and thin string;
* a kitchen scale (1 g);
* a multimeter;
* a phone camera with a ruler in the picture.

A dial indicator on a magnetic stand helps for M-A8 and M-D4 but is not essential.

**Priority.** **1** = it blocks the layout (Milestone 2) or the motor and gear choice
(Milestone 4); **2** = it blocks a detailed part; **3** = it improves a margin.

## A. The Etch A Sketch

| Id | What | Where / how | Tool | Now | Decides | Pri |
|---|---|---|---|---|---|---|
| M-A1 | **Width** of the body | across the sides at 4 places: at the front edge, at the knob line (about 19 mm back), at the window's front edge, and near the rear. Note any taper | 300 mm calipers, or a rule between two square blocks | 227.5 [R] | the collar's side walls and rails | 1 |
| M-A2 | **Depth**, front edge to rear edge | at the centre line and near each side | same | 186 [R] | the collar's length; the kickstand's pivot | 2 |
| M-A3 | **Thickness**, lowest point of the back to the front face | at 6 places: the front-left corner, front centre, front-right corner, beside each knob, and at the window's front edge, 3 readings each, to 0.1 mm. Is the face flat or crowned? | calipers (depth rod from a straightedge laid across the face) | 29.0 "about" [V] | the collar's clamp height and stop. **A ±0.3 mm difference decides fit or crush** | 1 |
| M-A4 | **Side and corner profile** | Are the sides vertical, rounded or tapered? What are the edge radii between face and side and between back and side? Photograph each edge against a ruler, or trace it with a contour gauge. Plan corner radius | contour gauge or radius gauges; photos | corner 2.0 [R]; profile unknown | the collar's side walls must bear on real surfaces | 1 |
| M-A5 | **Drawing window boundary** | the distance from the toy's **front (bottom) edge** to the near edge of the window opening, at the centre and near each end; from **each side edge** to the window; the window's depth and corner radius; whether a raised lip or bezel surrounds it, and its height. Measure the opening in the face, not the grey area inside it | calipers (depth rod from the edge) | 45 / 30 / 115 [P] | **the clamp's rear boundary; the largest knob gear (the ratio); whether a NEMA 14 fits in the band in front of the window.** The most important single measurement | 1 |
| M-A6 | **Knob position** | from the front edge to each knob's near side and far side (average = the centre); the same from each side edge | calipers | knob_y 18.56 [R]; 19.0 from the side [R] | the smallest gear centre distance; the knob keep-outs | 1 |
| M-A7 | **Knob size and base** | diameter over the knurl (3 readings, rotated); height of the knob top above the face; is the top flat? Is there a raised collar or boss at the knob's base (diameter, height) within 16 mm of the axis? | calipers | 28.29 / 10.9 [R] | the press-fit socket (keep it), the socket's reach, the collar's knob opening | 1 |
| M-A8 | **Knob shaft play** | push each knob sideways and up/down by hand: how far does it move? With a feeler gauge against a block fixed to the face, or a dial indicator | feeler gauges or dial indicator | unknown | how strictly a gear can be located both on the knob and in a bore (audit D2) | 2 |
| M-A9 | **Map of the face in front of the window** | photograph the face square-on with a rule along the front edge. Mark printed or embossed lettering, screws, mould marks, and any area that is not flat or that you would not want pressed | photo + rule | unknown | where the collar's upper section may bear | 1 |
| M-A10 | **The back** | Does the ridge (2.5 high, 1 wide, 3 in from the edge [V]) run all the way round? Are there feet, screws or labels on the back? Is the back flat inside the ridge (straightedge and feeler)? | straightedge, feeler gauges, photo | partly [V] | the collar's bottom plate and its locating features | 1 |
| M-A11 | **Mass of the toy** | on a kitchen scale | kitchen scale | unknown | the kickstand; the clamp loads | 2 |
| M-A12 | **How much the housing gives** (optional) | press down with a known force (kitchen scale under the toy, 20 N then 50 N) at the front-edge band and near the sides; measure the dip with a dial indicator or feeler under a straightedge | kitchen scale, dial indicator | unknown | the collar's preload limit ("do not crush the housing") | 3 |

## B. Torque to turn the knobs (brief, section 5.2)

**Method.**

1. Take the knob gear (or the whole attachment) off.
2. Wind a thin string 3–4 turns round a drum of known radius on the knob. A printed sleeve
   that fits the knob works; so does the knob itself (radius 28.29 / 2 = 14.1 mm [R]).
3. Pull with the luggage scale, tangent to the drum, slowly and steadily.
4. Torque = force × drum radius. For example, 1.0 kgf = 9.81 N on a 14.1 mm radius is
   0.138 N·m = 13.8 N·cm.

Do every row for **each knob** and **both directions**, take **5 readings** and record the
largest and the typical value. Do it with the toy lying flat, and again at the kickstand angle
if one is chosen (M-G1).

| Id | What | Condition | Pri |
|---|---|---|---|
| M-B1 | **Breakaway torque** | the reading at which the knob starts to turn, the stylus in mid-screen | 1 |
| M-B2 | **Running torque** | the steady reading while the knob turns slowly (about one turn in 2 s) | 1 |
| M-B3 | **Torque near the edges** | the same with the stylus within 5 mm of each screen edge, and once with the stylus pushed into the edge (the case that lost steps at 150 units/s) | 1 |
| M-B4 | **Peak after a reversal** | turn one way, stop, then pull the other way: the peak while the slack is taken up | 1 |
| M-B5 | **Knob dead zone** | how far the knob turns after a reversal before the line moves (degrees, from a mark on the knob). This is the toy's own backlash | 2 |
| M-B6 | **Travel per knob turn** | draw a line over exactly 2 knob turns (marks on the knob), horizontal and vertical; measure the line | 1 |

M-B6 turns units into millimetres (audit D8). It is also the check for the oval circles: the
two axes may differ.

## C. The owned motors and drivers

| Id | What | How | Tool | Now | Pri |
|---|---|---|---|---|---|
| M-C1 | **Model** | photograph each motor's label; any text, wire colours, connector type. This gives the datasheet: holding torque, current, step angle | photo | unknown | 1 |
| M-C2 | **Coil resistance** | power off, motor unplugged: the resistance across each coil pair (the pairs read a few ohms; across pairs is open) | multimeter | unknown | 2 |
| M-C3 | **Step angle** | from the label, or: mark the pinion, jog 400 half-steps (one turn at 1.8°) and check the mark returns | console jog | 1.8 [P] | 2 |
| M-C4 | **Driver current limit** | each A4988's VREF, trimmer to GND, logic powered, motors as normal. Read the sense resistor marking (R068 or R100). I = VREF / (8 × Rcs) | multimeter | unknown | 1 |
| M-C5 | **Mounting holes** | centre-to-centre spacing of two adjacent holes (outer edge to outer edge less one hole diameter), the thread (does an M3 go in?), the usable depth (a screw with a pen mark). Did all eight screws go in on the printed body? | calipers, screw | 31 / M3 / 4 [P] | 1 |
| M-C6 | **Boss and body detail** | the boss diameter exactly; the body's corner chamfers; where the cable leaves and its length | calipers | boss "about 22" [V] | 2 |
| M-C7 | **Temperature after running** | after 10 min drawing at 90 units/s and again at 120 units/s: the motor case temperature | IR thermometer or a probe; by hand only as "warm/hot" | unknown | 2 |
| M-C8 | **Shaft flats as ground** | depth (across the flat) and length from the shaft end | calipers | 0.5 / 12 [D] | 3 |

## D. The printed prototype against the CAD

| Id | What | How | Tool | Now | Pri |
|---|---|---|---|---|---|
| M-D1 | **What is on the machine** | which print of each non-frozen part is fitted: knob gears (after 9f71bea?), gear covers (revision 4?), pinions, caps, clamp frames (keyed?), base plate, label; and the material of each | owner's record or photos | not recorded | 1 |
| M-D2 | **Stand-off of the case on the toy's face** | clamped as for drawing: the gap under each front shoe, and whether the body's walls touch the table (feeler under the front wall at both ends) | feeler gauges | "not quite flush" [O] | 1 |
| M-D3 | **The knob-gear bore in the printed body** | inside diameter, 3 readings rotated, both sides | calipers (inside jaws) | 38.8 model | 2 |
| M-D4 | **Gear backlash** | motor enabled and holding: rock the knob gear by hand and measure the movement at its rim (dial indicator, or a pen mark against a rule). Gear backlash in mm at r = 24.5 mm | dial indicator, or mark and rule | 0.30 design | 1 |
| M-D5 | **Centre distance as printed** | the motor shaft to the knob axis: calipers across the shaft and the knob gear's sleeve, less the half-diameters | calipers | 44.0 model | 2 |
| M-D6 | **Wear and rubbing** | photos of the gear teeth, the cover's inside, the deck under the gears, the socket fingers | photo | — | 2 |
| M-D7 | **Body as printed** | overall width over the ears (252.5) and the distance between the two knob bores (189.5) | calipers | model | 3 |
| M-D8 | **Toy movement during drawing** | pencil marks on the toy beside the clamps; run the `repeat` and `speed` machine tests (`firmware/machine_test.py`); do the marks move? | pencil, the machine test | not run | 1 |

## E. The CYD and its cables

| Id | What | How | Tool | Now | Pri |
|---|---|---|---|---|---|
| M-E1 | **USB connector(s) on the board** | micro-USB or USB-C (or both); which short edge; the centre's distance from the nearest long edge; the receptacle's height under the PCB and how far it stands past the board's edge | calipers, photo | stand-in model [R] | 1 |
| M-E2 | **The owner's USB cable** | plug overmold length, width and thickness; strain-relief boot length; cable diameter; the smallest comfortable bend radius (wrap round drill bits of falling size until it resists). If a right-angle plug or a panel-mount extension is wanted, the same for it | calipers, drill bits | unknown | 1 |
| M-E3 | **microSD** | the slot's position along the edge (from the nearest corner); how far a latched card stands out of or sits inside the board's edge; push-push or friction | calipers | stand-in [R] | 1 |
| M-E4 | **Board heights** | the LCD and touch top above the PCB (screen flushness); PCB thickness; the tallest part on the back; the plugged height of the P1, P3 and CN1 cables | calipers | 3.5 [R] / 1.6 [P] / 7 [P] | 2 |
| M-E5 | **Photoresistor** | its position from the two nearest board edges and its height | calipers | from an image [R] | 3 |

## F. Power parts and electronics modules

| Id | What | How | Tool | Now | Pri |
|---|---|---|---|---|---|
| M-F1 | **Switch** | nut or collar diameter; how far the button stands out in front of the panel; the panel thickness it clamps (min–max); its DC rating (printed on it or its listing) | calipers | 16 [P]; 12.5 hole and 25 deep [V] | 1 |
| M-F2 | **Barrel jack and the adapter's plug** | the jack's nut across flats, thread length (panel range), body depth (25 [V]); the plug's body diameter and length, insertion depth, cable diameter and bend; polarity (multimeter on the plug) | calipers, multimeter | 14 [P] | 1 |
| M-F3 | **Modules as built** | outline, hole pattern and height (with heat sinks and headers) of each A4988 carrier, the MCP23017 module, the LM2596 module, the fuse holder and the terminal strips; a photo of the inside showing the wire bundles | calipers, photo | typical values | 2 |

## G. Kickstand and display

| Id | What | How | Pri |
|---|---|---|---|
| M-G1 | **Display angle wanted** (owner's decision) | the angle from the table, or more than one detent | 1 |
| M-G2 | **Mass and centre of gravity** | the whole machine with the toy fitted, on a kitchen scale; balance it on a dowel across X and then across Y and mark the lines | 1 |
| M-G3 | **Drawing when tilted** | prop the toy at the M-G1 angle and run M-B2 and a test drawing by hand: does the stylus behave and the picture hold? | 2 |
| M-G4 | **Surfaces** | the tables it will stand on (wood, glass, cloth): optional, for the feet | 3 |

## H. Printing and hardware

| Id | What | How | Pri |
|---|---|---|---|
| M-H1 | **Printer and material** | printer model and bed size (the collar round a 227.5 mm toy will be about 240–250 mm long); PLA or ABS for each part; shrinkage: print a 100 mm bar and measure it | 1 |
| M-H2 | **Hardware on hand** | M3 heat-set inserts (outer diameter, length), screw lengths, any metal pins or dowels (diameter, length), for the clamp pivots and an idler shaft | 2 |
| M-H3 | **Fit coupons** | V1's `coupon_thread`, `coupon_gear_mesh` and `coupon_knob_fit` results, if printed: what fitted | 2 |

## Physical tests later (not measurements)

These come after V2 parts exist. They are listed so that nobody claims them early:

* a printed fit test of the collar on the toy (insertion, removal, repeat position, no
  contact with the window or knobs);
* gear mesh and backlash on printed V2 gears;
* motor torque and temperature in the V2 brackets;
* the full machine-test set (`aspect`, `repeat`, `speed`) against the V1 results;
* the kickstand under knob operation;
* USB plug-in and removal through the left side;
* the SD card in and out.
