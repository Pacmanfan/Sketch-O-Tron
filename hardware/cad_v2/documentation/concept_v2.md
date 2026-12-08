# V2 concept model

SOT-MECH-011, REQ-CHAT-20261207-002. The complete V2 machine drawn as one model
(`assembly_v2.scad`), with pictures (`exports/renders/`).

**What this is.** A concept to look at and to decide on. Where a measurement of
`measurements_required.md` is missing, the model uses an assumed value: tagged `[A]` in
`config_v2.scad` and listed in `assumptions_v2.md`. The owner asked for this on 2026-12-07
("Use the measurements from before. make assumptions, make this happen").

**What this is not.** A design to print. No printable file is exported, and
`build_v2.py check` fails if one appears. Nothing here is physically verified. Parts of the
brief that this concept does not meet, and details not modelled, are listed in sections 12
and 13.

**V1 is untouched.** No printed part is changed or invalidated by this work.

## 1. The machine in one paragraph

A low console in front of the toy, 250 mm wide, with the display tilted 18° toward the user in
its sloping top. The body is one rounded surface split along a beltline: ivory below,
turquoise above, a chrome bead on the seam. The two knob gears sit on the toy's knobs under
round "hubcaps" that show through chrome rings; each gear housing runs forward over its motor
and tapers to a point on the dash, like a fender. The toy lies on a bottom plate between two
side walls and is held by a hood that lifts off after two quarter turns. A wire-style kickstand
folds flat into the underside.

| | V2 concept | V1 as printed |
|---|---|---|
| Top of the body above the toy's face, between the knobs | 9 mm | 11.55 mm (deck) |
| Top of the gear housings above the face | 13.5 mm | 28.7 mm (cover domes) |
| Top of the knob caps above the face | 17 mm | 39.7 mm |
| Overall height, table to cap top | 58.2 mm | 76.9 mm |
| Table to the toy's lowest point | 12.2 mm | 8.2 mm |
| Width | 250 mm | 252.5 mm (267.4 over the clamp frames) |
| Body in front of the toy's front edge | 78 mm | 61.4 mm |
| Reduction, motor to knob | 30 : 49 = 1.633 | 39 : 49 = 1.256 |

V1's figures are from `audit_v1_baseline.md`. V2 is lower and narrower but reaches 17 mm
further forward: the display lies on a slope in front of the motors instead of on a deck
between them.

The fascia is slimmer because the motor stands lower: see section 5.

## 2. Coordinates and the body surface

X to the right with X = 0 on the toy's centre line; Y away from the user with Y = 0 at the
toy's front edge; Z up from the toy's lowest point (the ridge under its back).

The body is one closed surface, `pebble()` in `lib/skin_v2.scad`:

* **Plan:** half width 125, straight sides forward to Y = −57.5, front corners of radius 15,
  a bowed front (radius 1100) with the nose at Y = −78.1.
* **Top:** a plane through (Y = −66, Z = 19) rising 18° toward the toy (the dash), levelling
  at Z = 38 where the removable hood begins, and ending in a rounded lip 1.5 mm in front of
  the drawing window.
* **Underside:** the console's belly at Z = −10.7, stepping up behind the motors to the
  3.5 mm plate under the toy.
* **Beltline:** the widest contour. Level at Z = 29.5 beside the toy (0.5 mm above its face);
  in front of the toy it runs down parallel to the dash, 5 mm below it, to Z = 11.5 at the
  nose. Top and underside both roll over to it.

Chassis, dash and hood are cut out of this one surface, so they always meet.

## 3. Parts

| Part | Colour in the pictures | What it is |
|---|---|---|
| Chassis | ivory | Everything below the beltline: console tub, the wall the toy stands against, bottom plate with locating ribs, side walls beside the toy, the plate's tongue to Y = 84 with the kickstand hinge and two heel feet, the side coves, the card's recess |
| Dash | turquoise | Fixed top of the console, forward of Y = −8: display opening, front halves of the gear housings, the ledge the hood's front edge lies on |
| Hood | turquoise | The removable upper clamp section, Y = −8 to 43.5: rear halves of the gear housings with the hubcap openings, four lugs, the felt's beam and the rear lip |
| Knob gear, 2 | orange gear, cream cap | 49 teeth, module 1, spur, 7 mm wide; V1's press-fit socket (six fingers, 0.25 mm clearance) under a domed cap with a dot |
| Pinion, 2 | yellow | 30 teeth, 8 mm wide, on the motor shaft |
| Motor cartridge, 2 | grey | Plate on the motor's face, three walls, the pan that closes the belly |
| Belly hatch | ivory | Carries the electronics |
| Kickstand | chrome | Two arms and a foot bar |
| Trim | chrome | Beltline bead, hubcap rings, display frame, name badge |

Bought parts drawn for reference: the toy, the display board, two NEMA 14 motors, the power
button, a USB panel socket with its internal cable, the barrel jack, two A4988, the MCP23017,
the LM2596, two quarter-turn fasteners, two hinge pins, a felt strip.

## 4. Clamping the toy

The brief's perimeter collar: bottom plate, side walls, upper section, rear boundary.

* **Bottom plate.** The toy's ridge stands on it. Two ribs (2.2 mm high, 0.4 mm clear) take
  the ridge's front run between them and stop the toy toward and away from the user; two more
  inside the ridge's side runs stop it to the left and right. These rest on A-03 (the ridge
  runs all round).
* **Side walls.** 0.5 mm from the toy's sides, up to the beltline.
* **Hood.** Its underside is 1.0 mm above the toy's face. One felt strip, 124 × 7 mm and
  1.2 mm thick, pressed to 1.0 mm, is the only thing that touches the face. It lies at
  Y = 34 to 41, just in front of the window.
* **Locks.** Two quarter-turn fasteners in the side walls at Y = 37, in line with the felt, so
  the clamping force tips nothing. Each passes through a lug of the hood that drops 15.5 mm
  into the side wall. Two shorter lugs at the front only locate the hood.
* **Positive stops.** The hood rests on the side walls' tops and on a ledge of the dash. How far
  the felt is pressed is set by those surfaces, not by how hard the fasteners are turned.
* **Rear boundary.** Hood and side walls end at Y = 43.5; the window is assumed to begin at
  Y = 45 (A-01). The knob gear housings reach Y = 47.1 beside the window, outside its corner.
* **Nothing loads the knobs.** The hood has a 0.8 mm gap round each hubcap.

**Taking the toy out:** two quarter turns, lift the hood straight up, lift the toy straight up
with its knob gears on. Electronics and motors stay. The spur teeth slide out of mesh axially,
which herringbone teeth cannot do; that is why V2's gears are spur.

## 5. Motors and gears

* **Pair:** 30 : 49, module 1, centre distance 39.5 mm. The motor axis is straight in front of
  its knob, 39.5 mm from it. With the knob gear under a cover this is the highest single-stage ratio
  that fits a 35.2 mm motor in front of the toy (`gear_calculations.md`, section 3).
* **Step rate:** with the drawing unit kept the same length, 120 units/s needs 624 step
  events per second, inside the rate the firmware reaches without lag (720).
* **Height.** The motor's face is at Z = 26, 3 mm below the toy's face; its body goes down to
  Z = −8. Motor, shaft and pinion together are 46.5 mm tall. That is what sets the body's
  thickness, and it rests on assumption A-06: a NEMA 14 motor 34 mm long with its shaft
  shortened to 12.5 mm. A 26 mm motor with its shaft as sold (20.5 mm) is the same height.
* **One datum per gear.** The knob gear sits on the knob alone; the pinion on the motor shaft
  alone. No printed bore guides the knob gear (audit items D2 and P1).
* **Cartridge.** Each motor is screwed to a carrier that leaves downward through the belly
  with its pinion, without opening the clamp. The carrier's pan closes the opening flush with
  the underside. The mesh is adjusted by the pan's slotted screw holes (not modelled).
* **Torque.** Not known. `motor_comparison.md` found that a NEMA 14 does not obviously give more
  knob torque than the owned motor even with the higher ratio. M-B (knob torque) decides.

## 6. Display, card, connectors

* **Display board** in the dash, centre at Y = −40, the LCD 0.8 mm under the surface, the
  firmware's orientation unchanged: USB at the right end, card slot on the edge toward the
  user.
* **Card.** A recess in the chin, 34 × 9 mm, runs from the chin to the board's front edge:
  closed all round, with a slot for the card in its end wall. The card stands about 2.5 mm
  into it (A-09) and about 12 mm inside the chin, under the trim.
* **Left side:** a cove under the beltline, forward of the motors, with the power button and,
  immediately in front of it, the USB panel socket.
* **Right side:** the same cove, with the barrel jack.
* **No connector faces the front.** The card's recess does, because that is where the board's
  slot is.
* **USB path.** A right-angle plug at the board's right end; the cable goes down behind the
  card's recess, across the console on top of the kickstand's recess (two printed clips), to
  the socket in the left cove. It passes no gear and no motor.
* **12 V path.** From the jack on the right across the same way to the button on the left, then
  to the terminal strip on the belly hatch.
* **Electronics.** LM2596, terminal strip, MCP23017 and two A4988 on the belly hatch, between
  the kickstand's arms. Architecture unchanged.

## 7. Kickstand

* Two arms 125 mm apart and a foot bar, 128 mm from hinge to bar, section 10 × 6 mm. Drawn as
  one chrome part; a printed frame or bent 6 mm rod both fit the recess.
* **Stowed:** it lies in a recess flush with the console's underside and under the bottom
  plate, hinged under the plate's rear edge (Y = 76). A notch in front of the bar takes a
  fingertip.
* **Open:** 55° from the underside. Behind the hinge each arm has a heel whose slanted face
  meets the plate's underside: the hard stop. The machine then stands on two dome feet on its
  chin and on the foot bar, at **55° from the table** (the model's figure).
* **It cannot fold by itself.** The foot bar is behind the hinge, so the machine's weight
  pushes the arms against the stop, not away from it.
* **Balance** (with assumed masses, A-13): the centre of gravity is 39 mm behind the chin
  feet on a 130 mm support, 30 % of the way. Estimated load: about 0.2 N·m at the hinges,
  roughly 20 to 25 N on each heel. Not a calculation to rely on before M-G2.
* It crosses no cable, no hatch and no motor cartridge: its arms run between the hatch and the
  cartridges.
* **Not modelled:** the detent that holds it stowed and open when the machine is lifted.

Flat on the table the machine stands on two feet under the console's front corners and two
under the plate's tongue, 128 mm apart; the toy's weight goes straight down through the plate.

## 8. Service

| To reach | Do |
|---|---|
| The toy | Two quarter turns, lift the hood, lift the toy |
| A motor or pinion | Four screws under the belly, pull the cartridge down, unplug its lead |
| The electronics | The belly hatch |
| The display board, the cables | The dash (after the hood) |
| The card | The recess in the chin |

## 9. Assembly order (concept)

1. Chassis: press in the hinge pins with the kickstand; fit the jack, the button and the USB
   socket in the coves.
2. Hatch with the modules, wired; lay the USB and 12 V cables in their clips.
3. Dash: fit the display board, plug in the right-angle USB plug and the bus; close the dash on
   the chassis.
4. Motor cartridges from below, with their pinions; plug in their leads.
5. Press the knob gears on the toy's knobs; lower the toy into the nest.
6. Hood on, two quarter turns.

Disassembly is the reverse; steps 5 and 6 alone free the toy.

## 10. Hardware (concept, not a bill of materials)

2 NEMA 14 motors; 8 M3 screws for them; 8 screws for the two pans; 2 quarter-turn fasteners
with their receptacles; 2 hinge pins Ø 3; screws for the dash, the hatch and the modules
(positions not modelled); one felt strip; 4 stick-on feet and 2 dome feet; a right-angle
micro-USB plug with a panel-socket extension; the existing switch, jack and modules.

## 11. What the check verifies

`python3 hardware/cad_v2/build_v2.py check` builds every scene and then intersects groups of
parts; each intersection must be empty.

| Check | Statement |
|---|---|
| window | nothing stands over the drawing window |
| toy, knobs | the toy's body and its knobs touch no part |
| gears, mesh | the gears turn free of the body; the teeth of a pair do not touch |
| drive | motors, carriers and pinions clear the body and the stowed kickstand |
| inside | the display board and the modules fit |
| panels | button, USB socket and jack clear the body, the motors, the board, the modules and the kickstand |
| locks, cables | the fasteners sit in their bores; the cable routes are free |
| stand | the kickstand swings free at 0°, 27.5° and 55° |
| hood_off | the hood lifts straight off |
| toy_out | the toy lifts straight out with its knob gears |
| motor_out | a motor cartridge leaves downward with its pinion |

These are statements about the model. They found and removed collisions in it. They say
nothing about the real toy, the real motors or a printed part.

## 12. Where this concept departs from the brief

1. **The owned motor does not fit this body.** The brief asks for mounts that take either
   motor. The body is as thin as a 46.5 mm motor stack allows. The owned motor (41.75 mm
   square, 37.75 long, boss 2, shaft 20: 59.75 mm in all) needs a belly about 13 mm deeper
   with its shaft as it is, about 4 mm deeper with its shaft shortened in the same way, a
   wider opening, and a 37-tooth pinion at 43 mm centre distance (ratio 1.324).
   So this concept commits to a NEMA 14-size motor, which the brief says
   not to do before the knob torque is measured. **Owner's decision:** keep it slim and decide
   after M-B, or deepen and widen the motor bays now to keep both.
2. **A shortened motor shaft** (or a 26 mm motor) is assumed. Cutting a shaft is a
   modification of a bought part.
3. **Spur gears, not herringbone.** Justified by assembly: section 4.
4. **The card's recess faces the front.** The brief prefers a pocket or a side opening and
   forbids front-facing plugs; this is a pocket, in the front.
5. **Reaching the card.** It is 12 mm inside a recess 9 mm high: fingertips or tweezers, not a
   pinch. If that is not good enough, the alternatives are a larger scoop that interrupts the
   beltline, or a card extension.
6. **The internal USB cable** is reached through the hatch only in part; changing it means
   taking the dash off. The outside cable plugs in from the left without opening anything.
7. **One exposed fastener head on each side** (the quarter-turn locks). The brief asks for
   locks "visually integrated into the side styling"; they are drawn as chrome discs.

## 13. Not modelled yet

Screws and bosses that join dash and chassis; how the display board is held in the dash; the
modules' standoffs and the hatch's screws; the quarter-turn receptacles; the kickstand's
detent; the pan's slotted holes; ribs inside the shells; the hollowing of the solid side walls
beside the toy; strain relief at the jack. Print orientation, supports and shrinkage are not
examined: whether each part prints without supports is not known. No strength calculation.

## 14. Pictures

`python3 hardware/cad_v2/build_v2.py renders` writes them to `exports/renders/`. They are
OpenSCAD renderings: flat shading, no reflections, opaque parts.

| File | View |
|---|---|
| `v2_three_quarter.png`, `v2_three_quarter_right.png` | three-quarter, front left and front right |
| `v2_front.png`, `v2_rear.png`, `v2_left.png`, `v2_right.png`, `v2_top.png`, `v2_bottom.png` | the six sides |
| `v2_rear_three_quarter.png` | three-quarter from the rear |
| `v2_clamp_open.png`, `v2_clamp_nest.png` | the clamping interface |
| `v2_section_knob.png`, `v2_section_mid.png` | sections through a knob and through the centre line (45 mm slabs) |
| `v2_motor_gears.png` | motor and gear arrangement |
| `v2_cable_routing.png` | display board and cables |
| `v2_kickstand_deployed.png`, `v2_kickstand_side.png`, `v2_kickstand_stowed.png` | kickstand |
| `v2_exploded.png` | exploded view |
