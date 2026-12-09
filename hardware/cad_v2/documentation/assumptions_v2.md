# V2 concept model: what is assumed

SOT-MECH-011, REQ-CHAT-20261207-002. On 2026-12-07 the owner asked for the complete concept
with renderings: "Use the measurements from before. make assumptions, make this happen."
Every value measured or recorded before is kept. Each missing one is filled in below, with the
measurement of `measurements_required.md` that replaces it.

**2026-12-08 (REQ-CHAT-20261208-001).** The owner chose the owned motors. A-06 no longer
assumes a motor: the motor drawn is the one the owner measured, unmodified. What A-06 still
assumes is listed there. A-13's masses are raised for the heavier motors.

**Rule.** An assumed value carries the tag `[A]` in `config_v2.scad`. Since 2026-12-09 the
parts are printable (the owner's decision, REQ-CHAT-20261208-003: gauges first): the gauges of
`print_guide_v2.md` check the window, the knob axes, the toy's sides, the motor's holes and
boss and the display opening on the real parts before the large parts are printed. When a
measurement or a gauge's reading arrives, the value changes, the tag becomes `[V]`, and
`python3 hardware/cad_v2/build_v2.py check` shows what no longer fits; `print` writes the
parts again.

## Assumptions

| Id | Assumed | Replaced by | What it decides | If it is wrong |
|---|---|---|---|---|
| A-01 | The drawing window begins 45 mm behind the toy's front edge, 30 mm in from each side, and is 115 mm high (the values used before) | M-A5 | The hood's rear edge (43.5); the largest knob gear (49 teeth) | A nearer window: the hood and the side walls get shorter and the knob gear smaller, so the ratio drops. A farther one: more clamp, a larger gear possible |
| A-02 | The toy's sides are vertical and its width is the reference model's 227.5 mm; 0.5 mm clearance each side | M-A1, M-A4 | The side walls' position | The toy does not go in, or rattles. Rounded sides need shaped walls |
| A-03 | The ridge under the toy (2.5 high, 1 wide, 3 in from the edge: measured) runs all the way round | M-A10 | The locating ribs: the toy's only stops in X and Y | No ridge on some side: that stop is missing and the side walls or the console wall must locate the toy instead |
| A-04 | The face in front of the window is flat and may be pressed lightly; a 1.2 mm felt strip pressed to 1.0 mm holds the toy | M-A3, M-A9, M-A12 | The hood's height over the face (1.0 mm) | Raised lettering or a crowned face: the hood must clear it and the felt moves or thickens |
| A-06 | The owned motor's mounting holes are on a 31 mm square and its step is 1.8° (the usual NEMA 17 values; neither was measured). Its torque at 37 : 49 is enough: it draws on V1 at 39 : 49 | M-C5, M-C1 to M-C4, M-B1 to M-B4 | The holes in the carrier's plate; the step rates of `gear_calculations.md`; the margin of the drive | Another hole pattern: the carrier's plate changes, nothing else. Another step angle: the steps per unit and the step rates change in proportion. Too little margin at the knob: a lower top speed, as on V1 |
| A-07 | A right-angle micro-USB plug 10 × 16 × 7 mm at the board's right end, a 3.5 mm cable, a panel socket with a 12 × 6.5 mm opening and a body 9 × 14 × 18 mm | M-E1, M-E2 | The room at the board's right end; the left cove; the cable's path | USB-C, or a larger plug or socket: the cove and the socket's place change. The socket's body is about 0.5 mm from the front corner's wall |
| A-08 | The board is 1.6 mm thick, its tallest back-side part 7 mm; the display opening is 59.5 × 45 mm | M-E4 | The display frame; the depth under the dash | A wrong opening hides part of the picture or shows the panel's edge |
| A-09 | A card stands 2.5 mm past the board's edge | M-E3 | The card's recess and the slot in its end wall | The card cannot be gripped, or stands too far into the recess |
| A-10 | The switch's collar is 16 mm, its button stands 3 mm out; the jack's nut is 14 mm across flats; the adapter's plug is 10 mm thick | M-F1, M-F2 | The coves' height and depth | A larger collar does not fit a cove 18 mm high |
| A-11 | Typical module sizes: A4988 20.3 × 15.3 × 15, MCP23017 26 × 17 × 9, LM2596 43.2 × 21 × 14 mm | M-F3 | The belly hatch's layout | A larger module: the layout changes; the hatch is 110 × 34 mm |
| A-12 | The printer's bed is at least 256 mm wide. **Confirmed by the owner, 2026-12-08: a Bambu X1C, 256 × 256 × 256 mm** (REQ-CHAT-20261208-003; `bed_size`) | M-H1 | The 250 mm body in one piece | A smaller bed: the chassis, dash and hood are split |
| A-13 | The toy weighs 0.5 kg, the machine 1.15 kg (with two motors of 0.28 kg each, a usual weight for their size; not weighed); centres of gravity estimated; the kickstand opens 55° | M-A11, M-G1, M-G2 | The kickstand's angle, the balance and the loads on the foot and on the stop | Another angle wanted: the panel's length or the stop rib's slope changes. A heavier toy moves the balance rearward and raises the load on the stop |

A-05 is not used.

## Reference values the model also rests on

These were in the model before and are not new assumptions, but they are not measured
either. They come from a reference model of the toy (tag `[R]`):

| Value | Now | Measurement |
|---|---|---|
| Toy width, depth | 227.5, 186 mm | M-A1, M-A2 |
| Knob axes behind the front edge (their spacing, 189.5 mm, is measured) | 18.56 mm | M-A6 |
| Knob diameter, knob top above the face | 28.29, 10.9 mm | M-A7 |
| Display board, LCD, where its USB and card sockets are | 86 × 50, 69.2 × 50 × 3.5 mm; USB at the right end, card on the edge toward the user | M-E1, M-E3, M-E4 |
| Owned motor: mounting-hole square (a placeholder, tag `[P]`: the NEMA 17 value) | 31 mm | M-C5 |

The knob gears, the gear housings and the motor positions follow from the knob axes: a
different M-A6 moves all of them forward or back.

## Measured values kept

Toy thickness 29.0 mm; ridge 2.5 high, 1 wide, 3 in; knob spacing 189.5 mm; owned motor
41.75 square × 37.75, shaft Ø 5 × 20, boss Ø 22 × 2; switch hole 12.5 mm, 25 mm deep; jack
hole 11 mm, 25 mm deep. From the firmware: half step, 4 steps per unit, 120 units/s maximum,
no lag up to 720 events per second.

## Order of measurements

The three that could change the whole concept, first:

1. **M-A5, the window.** Decides A-01: the clamp's depth and the size of the knob gear.
2. **M-A6, the knob axes.** Moves the whole drive. The pair fits the owned motor with 0.26 mm
   to spare (43 mm against 42.74): knob axes 0.3 mm farther behind the toy's front edge than
   the reference model's need one more pinion tooth (38 : 49).
3. **M-C5, the owned motor's mounting holes.** Decides the carrier's plate.

Then M-A1, M-A4, M-A10 (the nest), M-E1 to M-E4 (the board), M-F1 to M-F3 (the coves and the
hatch), M-A11 and M-G1, M-G2 (the kickstand), and M-B1 to M-B4 (the knob torque: no longer a
choice of motor, but the drive's margin).
