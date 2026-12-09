# V2 concept model

SOT-MECH-011. Requests: REQ-CHAT-20261207-002 (the concept and its pictures) and
REQ-CHAT-20261208-001 (redrawn on the owned motors, with a heavier kickstand). The complete
V2 machine drawn as one model (`assembly_v2.scad`), with pictures (`exports/renders/`).

**What this is.** A concept to look at and to decide on. Where a measurement of
`measurements_required.md` is missing, the model uses an assumed value: tagged `[A]` in
`config_v2.scad` and listed in `assumptions_v2.md`. The owner asked for this on 2026-12-07
("Use the measurements from before. make assumptions, make this happen").

**The print set (2026-12-09).** The owner asked to get the models "into a printable state"
and chose gauges first (REQ-CHAT-20261208-003). The parts now carry their fastenings and print
features, and `build_v2.py print` writes them turned for the bed into `exports/print/`, with
three gauges to print first that check the assumed values on the real toy, motor and display
board: `print_guide_v2.md`. The concept STL files of 2026-12-08 (`build_v2.py stl`,
`exports/concept-stl/CONCEPT_V2_*`) remain the shapes as they sit in the machine. Nothing here
is physically verified; nothing has been printed. Parts of the brief that this concept does
not meet, and details not modelled, are listed in sections 12 and 13.

**V1 is untouched.** No printed part is changed or invalidated by this work.

## 0. What changed on 2026-12-08

The owner decided two things after seeing the first concept: "let's redesign v2 to use the
same motors that we're using now - the nema 17 size instead of the smaller 14 ones. the
kickstand needs to be thicker and sturdier. It also needs a way to ensure it doesn't swing
too wide open."

| | Now | First concept (2026-12-07) |
|---|---|---|
| Motor | The owned motor as measured: 41.75 mm square, 37.75 long, shaft 20 mm, not shortened | NEMA 14, 34 mm long, shaft shortened to 12.5 mm (assumed) |
| Gear pair | 37 : 49, centre distance 43 mm, ratio 1.324 | 30 : 49, 39.5 mm, ratio 1.633 |
| Where the motor's length goes | Into two pods under the console, 12.25 mm deep | Inside the console |
| Table to the toy's lowest point | 24.5 mm | 12.2 mm |
| Overall height | 70.5 mm | 58.2 mm |
| Body in front of the toy | 84.9 mm | 78.1 mm |
| Kickstand | A solid panel 127 × 132 × 11 mm on one Ø 4 steel pin held in three places | Two arms 10 × 6 mm and a foot bar |
| Opening limit | The panel's tail meets a rib of the chassis across 114 mm | A heel on each arm |
| Held stowed and open | Magnets, both positions | Not modelled |

Nothing above the toy's face changed: the hood, the gear housings and the hubcaps are as
they were. The upper clamp, the locks, the nest and the card's recess are unchanged.

## 1. The machine in one paragraph

A low console in front of the toy, 250 mm wide, with the display tilted 18° toward the user in
its sloping top. The body is one rounded surface split along a beltline: ivory below,
turquoise above, a chrome bead on the seam. The two knob gears sit on the toy's knobs under
round "hubcaps" that show through chrome rings; each gear housing runs forward over its motor
and tapers to a point on the dash, like a fender. Under each fender the motor hangs in a
rounded pod below the console. The toy lies on a bottom plate between two side walls and is
held by a hood that lifts off after two thumb knobs are undone. A turquoise panel folds flat between
the two pods and opens to stand the machine up.

| | V2 concept | V1 as printed |
|---|---|---|
| Top of the body above the toy's face, between the knobs | 9 mm | 11.55 mm (deck) |
| Top of the gear housings above the face | 13.5 mm | 28.7 mm (cover domes) |
| Top of the knob caps above the face | 17 mm | 39.7 mm |
| Overall height, table to cap top | 70.5 mm | 76.9 mm |
| Table to the toy's lowest point | 24.5 mm | 8.2 mm |
| Width | 250 mm | 252.5 mm (267.4 over the clamp frames) |
| Body in front of the toy's front edge | 84.9 mm | 61.4 mm |
| Reduction, motor to knob | 37 : 49 = 1.324 | 39 : 49 = 1.256 |

V1's figures are from `audit_v1_baseline.md`. Against V1, the fascia above the toy is much
lower and the machine is 6 mm lower overall, but the toy lies 16 mm higher off the table and
the body reaches 23.5 mm further forward. Both follow from the owned motor: section 5.

## 2. Coordinates and the body surface

X to the right with X = 0 on the toy's centre line; Y away from the user with Y = 0 at the
toy's front edge; Z up from the toy's lowest point (the ridge under its back).

The body is one closed surface, `pebble()` in `lib/skin_v2.scad`:

* **Plan:** half width 125, straight sides forward to Y = −64.3, front corners of radius 15,
  a bowed front (radius 1100) with the nose at Y = −84.9.
* **Top:** a plane through (Y = −72.8, Z = 19) rising 18° toward the toy (the dash). It
  levels at Z = 38 about 6 mm in front of the seam where the removable hood begins, and ends
  in a rounded lip 1.5 mm in front of the drawing window.
* **Underside:** the console's belly at Z = −10.7, stepping up behind the motors to the
  3.5 mm plate under the toy.
* **Beltline:** the widest contour. Level at Z = 29.5 beside the toy (0.5 mm above its face);
  in front of the toy it runs down parallel to the dash, 5 mm below it, to Z = 11.5 at the
  nose. Top and underside both roll over to it.

Chassis, dash and hood are cut out of this one surface, so they always meet. Two things are
added under it: the motor pods under the console (section 5) and the sill under the rear of
the bottom plate (section 7). Both end at Z = −22.95, and the machine stands on them.

## 3. Parts

| Part | Colour in the pictures | What it is |
|---|---|---|
| Chassis | ivory | Everything below the beltline: console tub with the two motor pods under it, the wall the toy stands against, bottom plate with locating ribs, side walls beside the toy, the plate's tongue to Y = 95 with the sill (two cheeks, a rear wall, the centre knuckle and the stop rib), the side coves, the card's recess |
| Dash | turquoise | Fixed top of the console, forward of Y = −8: display opening, front halves of the gear housings, the ledge the hood's front edge lies on |
| Hood | turquoise | The removable upper clamp section, Y = −8 to 43.5: rear halves of the gear housings with the hubcap openings, four lugs (the rear two take the insert of a thumb knob's screw), the felt's beam, the badge's seat and the rear lip |
| Knob gear, 2 | orange gear, cream cap | 49 teeth, module 1, spur, 7 mm wide; V1's press-fit socket (six fingers, 0.25 mm clearance) under a domed cap with a dot; one printed piece |
| Pinion, 2 | yellow | 37 teeth, 8 mm wide, with a Ø 18 hub down to the motor; the bore is a press fit, keyed to the shaft's flat where the flat is, with an M3 set screw in a short insert on the flat just under the teeth |
| Motor cartridge, 2 | grey | One printed piece: the plate on the motor's face, a front wall and a wall toward the middle, the pan that closes the pod with four ears, a countersunk screw in each into an insert in the pod |
| Belly hatch | ivory | Carries the electronics (on foam tape); two ears at its ends, a countersunk screw in each into an insert in a boss on the console's floor |
| Kickstand | turquoise, dark foot | A solid panel with a rubber sleeve on its foot edge; the edges of its top face are a 45° bevel (it is printed on that face) |
| Trim | chrome | Beltline bead (two strips in a seat along the seam), hubcap rings, display frame and name badge (in seats), the hood's two thumb knobs |

The dash is held by two countersunk screws through the hood ledge into posts on the console's
floor (under the hood, so hidden) and by two pairs of magnets at the nose; the display board
is screwed to four posts under the dash (short inserts). Every M3 screw into a printed part
goes into a heat-set insert, and the check proves each insert's hole, its 2 mm wall and the
screw's reach (the owner, 2026-12-09; `print_guide_v2.md`, section 5).

Bought parts drawn for reference: the toy, the display board, the two owned motors, the power
button, a USB panel socket with its internal cable, the barrel jack, two A4988, the MCP23017,
the LM2596, the M3 screws, one Ø 4 steel pin, twelve magnets (the owner's), a felt strip.

## 4. Clamping the toy

The brief's perimeter collar: bottom plate, side walls, upper section, rear boundary.
Unchanged from the first concept.

* **Bottom plate.** The toy's ridge stands on it. Two ribs (2.2 mm high, 0.4 mm clear) take
  the ridge's front run between them and stop the toy toward and away from the user; two more
  inside the ridge's side runs stop it to the left and right. These rest on A-03 (the ridge
  runs all round).
* **Side walls.** 0.5 mm from the toy's sides, up to the beltline.
* **Hood.** Its underside is 1.0 mm above the toy's face. One felt strip, 124 × 7 mm and
  1.2 mm thick, pressed to 1.0 mm, is the only thing that touches the face. It lies at
  Y = 34 to 41, just in front of the window.
* **Locks.** Two thumb screws in the side walls at Y = 36, in line with the felt, so the
  clamping force tips nothing: a printed silver knob, Ø 12 with ten rounded lobes, on an
  M3 × 8 cap screw pressed into it, standing in a counterbore. Each screw passes through the
  side wall into a short insert in a lug of the hood that drops 15.5 mm into the side wall.
  Two shorter lugs at the front only locate the hood.
* **Positive stops.** The hood rests on the side walls' tops and on a ledge of the dash. How far
  the felt is pressed is set by those surfaces, not by how hard the fasteners are turned.
* **Rear boundary.** Hood and side walls end at Y = 43.5; the window is assumed to begin at
  Y = 45 (A-01). The knob gear housings reach Y = 47.1 beside the window, outside its corner.
* **Nothing loads the knobs.** The hood has a 0.8 mm gap round each hubcap.

**Taking the toy out:** undo the two thumb knobs, lift the hood straight up, lift the toy straight up
with its knob gears on. Electronics and motors stay. The spur teeth slide out of mesh axially,
which herringbone teeth cannot do; that is why V2's gears are spur.

## 5. Motors and gears

* **The motor** is the owned one, as the owner measured it: body 41.75 mm square and
  37.75 mm long, boss Ø 22 × 2, shaft Ø 5 × 20. Nothing on it is modified.
* **Pair:** 37 : 49, module 1, centre distance 43 mm. The motor axis is straight in front of
  its knob. 43 mm is the smallest whole-tooth distance that keeps this motor's body in front
  of the toy (42.74 mm needed); the motor's rear face is 3.57 mm in front of the toy's front
  edge, behind a 2.3 mm wall. With the knob gear under a cover, 37 teeth is therefore the
  smallest pinion and 1.324 the highest single-stage ratio (`gear_calculations.md`,
  sections 3 and 7).
* **Against V1:** the same motor with 5.4 % more reduction: that much more torque at the knob
  before gear losses, and that much finer a step. V1 draws with this motor at 1.256.
* **Step rate:** to keep a drawing unit the same length, the steps per unit go from 4 to
  4.216 and 120 units/s needs 506 step events per second (the firmware ran without lag up to
  720). Or the steps per unit stay at 4 and the area is calibrated again: it comes out about
  589 × 409 units.
* **Height.** Motor, boss and shaft together are 59.75 mm. The shaft runs up through the
  pinion and ends 0.6 mm under the gear housing's roof, so the motor hangs as high as the
  housing allows: its face at Z = 17.5 (11.5 mm below the toy's face), its bottom at
  Z = −20.25. Raising it further would raise the gear housings.
* **Pods.** The console's underside stays at Z = −10.7, where the electronics need it. Each
  motor's lower end hangs in a pod under the console: 57 × 68 mm in plan, 12.25 mm deep, with
  walls 6 mm thick at the sides, 14 mm at the front and 9 mm at the rear, a rounded prow
  (radius 8) and a 3 mm bottom edge. The pods are 2.9 mm inside the body's widest contour.
  The machine stands on them.
* **One datum per gear.** The knob gear sits on the knob alone; the pinion on the motor shaft
  alone. No printed bore guides the knob gear (audit items D2 and P1).
* **Cartridge.** Each motor is screwed to a carrier: a plate on its face, a front wall and a
  wall toward the middle, and a pan. The carrier goes up into the pod from below; the pan's
  front and rear tabs lie in rebates of the pod's end walls, two screws each, and close the
  pod flush. It leaves downward with its pinion (Ø 39 through an opening 45 mm square),
  without opening the clamp. There is no carrier wall on the outboard side, where the side
  cove's back wall stands, and none at the rear. The mesh is adjusted by slotted holes in the
  tabs (not modelled).
* **Another motor.** The bay is as large as the owned motor needs. A NEMA 14 is smaller in
  every direction and would fit on a carrier of its own at the same axis with the same pinion.
  That carrier is not drawn.
* **Not known:** the motor's rating and step angle (1.8° is assumed throughout), its
  mounting-hole pitch (the NEMA 17 value of 31 mm is used, never measured), and the knob
  torque. The knob torque no longer decides the motor; it tells how much margin there is.

## 6. Display, card, connectors

The larger motor's front face is 6.8 mm further forward than the NEMA 14's was. Everything in
front of the motors moved forward by that much, and the body grew by it: the dash plane, the
display, the card's recess, the side coves and the nose. Their arrangement among themselves
is as before.

* **Display board** in the dash, centre at Y = −46.8, the LCD 0.8 mm under the surface, the
  firmware's orientation unchanged: USB at the right end, card slot on the edge toward the
  user.
* **Card.** A recess in the chin, 34 × 9 mm, runs from the chin to the board's front edge:
  closed all round, with a slot for the card in its end wall. The card stands about 2.5 mm
  into it (A-09) and about 12 mm inside the chin, under the trim.
* **Left side:** a cove under the beltline, forward of the motors (centre at Y = −55.3), with
  the power button and, immediately in front of it, the USB panel socket.
* **Right side:** the same cove, with the barrel jack.
* **No connector faces the front.** The card's recess does, because that is where the board's
  slot is.
* **USB path.** A right-angle plug at the board's right end; the cable goes down behind the
  card's recess, across the console's floor in front of the motors (two printed clips), to
  the socket in the left cove. It passes no gear and no motor.
* **12 V path.** From the jack on the right across the same way to the button on the left, then
  back past the left motor's inner side to the terminal strip on the belly hatch.
* **Electronics.** LM2596, terminal strip, MCP23017 and two A4988 on the belly hatch, between
  the two motors. Architecture unchanged.

## 7. Kickstand

The owner asked for a thicker, sturdier stand with a way to ensure it cannot swing too wide
open.

* **The panel.** One solid part, 127 mm wide, 132 mm from the hinge axis to the axis of the
  foot edge, 11 mm thick, every edge fully rounded. As solids, its section is about 39 times
  as stiff in bending as the first concept's two 10 × 6 mm arms. A rubber sleeve covers the
  foot edge.
* **The hinge.** One Ø 4 mm steel pin, 168 mm long, through both cheeks of the sill, the
  panel's two barrel halves and a centre knuckle between them. The pin is held in three
  places; its longest free span is 58.5 mm.
* **The sill** is the block under the rear of the bottom plate (Y = 66 to 95) that carries all
  this: two cheeks 21.5 × 29 mm beside the panel with the rear feet under them, a wall behind,
  the centre knuckle, and the stop rib.
* **The opening limit.** Behind the hinge the panel continues as a tail 11.5 mm long. When
  the panel has opened 55°, the tail's top face lies flat against the sloped face of the
  **stop rib**, a rib of the chassis under the bottom plate, in a band 114 mm wide and about
  8 mm deep. The panel cannot open further: it would have to pass through the chassis. The
  limit does not depend on friction, on a magnet or on how the pin fits. (The model keeps the
  two faces 0.15 mm apart so that the check can tell them from a collision; they meet about
  1° later.) Picture: `v2_kickstand_stop.png`.
* **It cannot fold by itself.** The foot is behind the hinge, so the machine's weight pushes
  the tail against the rib, not away from it.
* **Held in both positions.** Two magnet pairs (Ø 7.93 × 1.7, the owner's) in the panel and
  in the console's floor hold it stowed; two more (Ø 5.9 × 3) in the tail and in the stop rib
  hold it open when
  the machine is lifted. The magnets only hold; the rib is the limit. Their strength is not
  calculated or tested.
* **Open.** The machine stands on two dome feet on its chin and on the panel's foot edge, at
  **56° from the table**. The panel leans 21° back from the vertical. The support is 146 mm
  long.
* **Balance and loads** (with assumed masses, A-13: machine 1.15 kg, toy 0.5 kg): the centre
  of gravity is 40 mm behind the chin feet, 28 % of the way along the support. About 4.5 N
  rests on the foot edge. The stop then holds about 0.21 N·m, which is about 29 N on the
  contact band: 0.03 N/mm². A push of 20 N straight down on the toy's top edge raises that to
  about 136 N, 0.15 N/mm². These are estimates from the model, not tests, and not a
  strength calculation of a printed part.
* **Stowed.** The panel lies under the machine between the two motor pods, flush with their
  undersides and 1.25 mm under the console. Its front edge is exposed under the chin: a
  fingertip pulls it out. Nothing is cut into the console for it (the first concept had a
  channel through the console's floor).
* **It crosses no cable and no motor.** It does cover the electronics hatch when stowed:
  section 12.
* **Flat on the table** the machine stands on four feet: two on the motor pans, two under the
  sill's cheeks, 105 mm apart front to back. The stowed panel is 1.5 mm off the table.

## 8. Service

| To reach | Do |
|---|---|
| The toy | Two thumb screws, lift the hood, lift the toy |
| A motor or pinion | Four screws under its pod, pull the cartridge down, unplug its lead |
| The electronics | Swing the kickstand open, then two screws and the belly hatch |
| The display board, the cables | The dash (after the hood): two screws under the hood's front edge, lift it off its nose magnets |
| The card | The recess in the chin |

## 9. Assembly order (concept)

0. Heat-set inserts into the chassis (pods, hatch bosses, dash posts), the dash (display posts),
   the hood (rear lugs) and the pinions (hubs); the cap screws' heads into the two knobs;
   glue the beltline strips into the chassis's seat, the badge into
   the hood's, the display frame into the dash's, the rings onto the housings
   (`print_guide_v2.md`).
1. Chassis: press the magnets in (kickstand, nose); hold the kickstand panel between the
   cheeks and push the pin through; fit the jack, the button and the USB socket in the coves.
2. Hatch with the modules, wired, screwed on; lay the USB and 12 V cables in their clips.
3. Dash: screw the display board to its posts, plug in the right-angle USB plug and the bus;
   set the dash on the chassis (the nose magnets hold it) and drive its two screws.
4. Motor cartridges from below, with their pinions; plug in their leads.
5. Press the knob gears on the toy's knobs; lower the toy into the nest.
6. Hood on, two thumb knobs.

Disassembly is the reverse; steps 5 and 6 alone free the toy.

## 10. Hardware (concept, not a bill of materials)

The bought parts of the print set, with counts, are listed in `print_guide_v2.md`, sections
5 and 6: the 2 owned motors; M3 heat-set inserts (12 long, 8 short); M3 screws (8 cap M3 × 6,
2 cap M3 × 8 in the knobs, 12 countersunk, 4 pan head M3 × 4), 2 set screws M3 × 6; 1 steel
pin Ø 4 × 168 and what holds it in (not modelled); the owner's magnets, 8 of Ø 7.93 × 1.7 and
4 of Ø 5.9 × 3; a rubber sleeve or strip for the
foot edge; one felt strip; 4 stick-on feet and 2 dome feet; a right-angle micro-USB plug with
a panel-socket extension; the existing switch, jack and modules (on foam tape).

## 11. What the check verifies

`python3 hardware/cad_v2/build_v2.py check` builds every scene and then intersects groups of
parts; each intersection must be empty. It also recalculates `gear_calculations.md` and fails
on a failed row: section 7 there checks that the pair fits the owned motor in front of the
toy.

| Check | Statement |
|---|---|
| window | nothing stands over the drawing window |
| toy, knobs | the toy's body and its knobs touch no part |
| gears, mesh | the gears turn free of the body; the teeth of a pair do not touch |
| drive | motors, carriers and pinions clear the body and the stowed kickstand |
| inside | the display board and the modules fit |
| panels | button, USB socket and jack clear the body, the motors, the board, the modules and the kickstand |
| locks, cables | the hood's knobs and screws sit in their counterbores and bores; the cable routes are free |
| stand | the kickstand swings free at five positions from stowed to open, round its pin and its magnets |
| table | on its kickstand, only the chin's dome feet and the foot edge reach the table |
| flat | lying flat, only the feet reach the table |
| hood_off | the hood lifts straight off |
| toy_out | the toy lifts straight out with its knob gears |
| inserts, insert_walls | every insert's hole is clear and has 2 mm of printed material round it (`fasteners()` in `lib/parts_v2.scad`) |
| screws | no screw meets printed material outside its clearance and insert holes: none cuts its own thread, none bottoms |
| magnets | every magnet's pocket keeps 0.8 mm of material round it and behind it (`magnets()`) |
| motor_out | a motor cartridge leaves downward with its pinion |

These are statements about the model. They found and removed collisions in it. They say
nothing about the real toy, the real motors or a printed part.

## 12. Where this concept departs from the brief

1. **The lower body is deeper, not slimmer.** The brief asks for a slimmer lower chassis. The
   owned motor with its shaft is 59.75 mm tall, and the top of the gear housings was kept
   where it was, so the motors reach 22.95 mm below the toy's lowest point and the toy lies
   24.5 mm off the table (V1: 8.2 mm). Only the two pods are that deep; the console between
   them is as before.
2. **The body reaches 84.9 mm in front of the toy** (V1: 61.4 mm). The brief wants the power
   button and the USB socket on the left side, forward of the motors; with the larger motors
   that room has to be added in front.
3. **Spur gears, not herringbone.** Justified by assembly: section 4.
4. **The card's recess faces the front.** The brief prefers a pocket or a side opening and
   forbids front-facing plugs; this is a pocket, in the front.
5. **Reaching the card.** It is 12 mm inside a recess 9 mm high: fingertips or tweezers, not a
   pinch. If that is not good enough, the alternatives are a larger scoop that interrupts the
   beltline, or a card extension.
6. **The internal USB cable** is reached through the hatch only in part; changing it means
   taking the dash off. The outside cable plugs in from the left without opening anything.
7. **One exposed knob on each side** (the hood's thumb screws: printed silver knobs on M3
   cap screws, the owner's choice of 2026-12-09, in place of the quarter-turn locks). The
   brief asks for locks "visually integrated into the side styling"; the knobs stand in
   counterbores and match the other silver trim.
8. **The stowed kickstand covers the electronics hatch.** The brief asks that the stand
   obstruct no service panel. Open, it does not; stowed, it has to be swung open first.
9. **Only the owned motor's carrier is drawn.** The brief asks for mounts that take either
   motor. The bay takes a NEMA 14; its carrier is not modelled.

The first concept's departure "the owned motor does not fit this body" is closed by the
owner's decision; so is its assumed shortened shaft.

## 13. Not modelled yet

The modules' standoffs (they go on foam tape); what keeps the hinge pin from sliding out; how
the rubber sleeve and the magnets are fixed (glue); a NEMA 14 carrier; ribs inside the shells;
the hollowing of the solid side walls beside the toy; strain relief at the jack; the cable
clips. Print orientations and supports are worked out and checked by `build_v2.py print`
(`print_guide_v2.md`); shrinkage and the fits on the X1C are not known until the gauges and
the first parts are printed. No strength calculation beyond the estimate in section 7.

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
| `v2_kickstand_deployed.png`, `v2_kickstand_side.png`, `v2_kickstand_rear.png` | on the kickstand |
| `v2_kickstand_stop.png` | the opening limit: a section through the hinge, the tail against the stop rib |
| `v2_kickstand_stowed.png` | kickstand stowed, from below |
| `v2_exploded.png` | exploded view |
