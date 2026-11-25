# Design notes

What was decided, why, and what was considered and not done. Numbers are
from `config.scad` at the time of writing; `clearance_report.md` has the
current ones.

## Assumptions to confirm

1. **The toy lies flat on the desk, screen up**, with its bottom edge toward
   the user. "Below the knobs" is then "in front of the toy's bottom edge".
   The attachment is defined relative to the toy, so it also works with the
   toy propped up at an angle, but the display tilt and the feet were chosen
   for the flat position.
2. **The toy's dimensions are those of the reference model** (Printables
   153135, "dimensionally accurate model of an etch a sketch", no model
   number). It is 5 % narrower than the commonly quoted size of the classic
   toy. Everything that touches the toy follows these parameters and moves
   with them.

## Arrangement

```text
          toy (flat, screen up)
   +-----------------------------------------+
   |  (knob)                         (knob)  |      Y = 0: bottom edge of the toy
===+====|==============================|=====+===   bottom-edge wall, clips, cheeks
 | drive |  shoulder | console | shoulder | drive |
 | motor |           |  CYD    |          | motor |  about 72 mm in front of the toy
 +-------+-----------+---------+----------+-------+
                     user
```

* The **main bridge** is one printed box beam across the full width: floor,
  front wall, bottom-edge wall and four cross walls. The motor bays are tied
  together by it; the console only stands on it.
* Each **drive plate** carries its motor *and* the bearing of its knob
  spindle, so belt tension and gear forces stay inside the plate. The knob
  sees torque only.
* The **console** is a wedge with the bezel as its front face, 30 degrees
  from vertical (`display_tilt`).

## Transmission: the four options

The knob axis is 18.6 mm above the toy's bottom edge and the motor body is
41.75 mm square, so a motor "below the knob" cannot be coaxial with it: its
axis must be at least 43 mm away (half the motor, a wall, the toy's edge).
The motor shaft is parallel to the knob axis and points up.

| Option | Verdict | Reason |
|---|---|---|
| Direct, coaxial | **not possible in this layout** | A coaxial motor sits *above* the knob, which the layout rule forbids. |
| Right-angle (bevel) gears, motor lying down | evaluated, **not modelled** | Does not shorten anything: the motor's 42 mm body still has to clear the toy's edge, and the bevel pair sits above the knob like the pulley does. Printed bevel gears need shimming in two directions to control backlash and push axially on the spindle. |
| **Belt and pulleys (GT2)** | **default** (`transmission = "belt"`) | Parallel axes at a free centre distance is exactly what a belt does. Least backlash, quiet, tension set by sliding the motor in its slots. 20 : 60 teeth = 3 : 1, a standard closed 200 mm belt gives a 58.6 mm centre distance. Needs two purchased belts and (preferably) two purchased motor pulleys. |
| Printed spur gears | **modelled option** (`transmission = "gear"`) | Pinion 14, idler 37, knob gear 42 teeth, module 0.9: 58.5 mm centre distance (the motor slots take up the 0.1 mm difference), 3 : 1. Nothing to buy except an M5 axle, but two meshes of backlash, which a drawing machine shows as a step at every reversal. Use it if belts are not available; the firmware's backlash compensation would have to cover it. |

The choice is deliberately **not final**: tooth counts, belt length and the
option are parameters, and the motor torque and the torque the knobs need
are both unknown. 3 : 1 was chosen because it triples the torque and the
resolution of a motor whose data is not known; it also costs speed.

## Knob coupler

A cup that drops over the knob and floats on a hex (2 mm up, about 1 mm
down): no axial force on the toy, engagement depth sets itself, and
installation tolerates a toy that is thicker or thinner than modelled by the
float. Grip is by twelve crush ribs on a round bore, because the knob's
knurl is not measured; a knurled bore and a plain bore are parameters.
The misalignment the cup can absorb is small (the hex clearance and the
ribs). If the measured knob spacing differs from the model, change
`knob_spacing`, do not rely on the cup. An Oldham-type coupler would absorb
more and is the next step if binding shows up in testing.

## Retention

Lowered onto the toy from above, not slid on: rigid locating faces take the
loads (bottom-edge wall, cheeks at both sides, stop posts on the front
face), and six clips with noses under the toy's back edge keep it from
lifting off. The clips are horizontal beams that bend in the plane of the
layers. Removal is a firm pull upward on the housings; the noses have a
shallow return face so that they release without a tool.

Consequences worth knowing:

* The noses are under the toy, so **the toy's bottom edge is lifted 3.5 mm**
  and the toy tilts by about one degree.
* The clips resist lifting only moderately by design. Do not carry the
  assembly by the attachment.
* Whether the toy's back edge is square, rounded or chamfered is not known
  (`eas_back_edge_r`). The clip coupon answers it in a few minutes.
* Only two stop posts per side fit, both on the inboard side of the knob:
  the knob is 18.6 mm from the toy's side edge and the cup takes 16.4 of them.

## Console, microSD and micro-USB

* The board is turned so that its **microSD edge is up** (`cyd_flip`): the
  card is reached through a well in the console top, where nothing is in the
  way. The other orientation puts the slot at the bottom of the console, at
  the bridge wall, where a card cannot be inserted. **The firmware must use
  the matching screen rotation**; it is a setting, not a rebuild of the UI.
* The board is 5 mm above the middle of the bezel (`cyd_shift_u`) so that the
  card edge is about 4.6 mm below the console top instead of 9.6.
* **Micro-USB: a right-angle plug is required.** The connector is on a short
  edge of the board and points sideways at a motor housing 27 mm away. The
  knobs are 190 mm apart, the motors must be under them and the board is
  86 mm wide; a straight plug needs about 45 mm. Ways out, none taken yet:
  move the motors outward (`motor_offset_*`, makes the attachment wider than
  the toy), a longer belt with the motors further forward, or a console that
  protrudes in front of the motor housings. Programming over the board's
  serial header is also possible.

## Power input and switch

* **Barrel jack: on the right end wall**, low, in the space behind the motor
  (`jack_face` moves it to the left). The specification's first choice, the
  rear of the console, faces the toy: a straight plug there would lie across
  the toy's lower frame toward the drawing screen. The end wall is the
  alternative the specification allows.
* **Switch: on the console top**, behind the screen, shielded by the
  screen's upper edge. A raised guard was not modelled.
* The opening sizes are placeholders; coupons exist for both.

## Electronics

Nothing is selected, so nothing is shaped for a board: a removable tray
with a 10 mm grid of pilot holes, the floor underneath for power wiring,
cable ports from each motor bay, tie anchors. There is no battery
compartment.

## Remaining design decisions

1. Toy orientation and the measured toy dimensions (above).
2. Belt or gears; ratio; purchased or printed motor pulleys.
3. Micro-USB access: right-angle plug accepted, or one of the alternatives.
4. Jack and switch types; then their openings.
5. Drivers and regulator; then real mounting positions and ventilation.
6. Splitting the main bridge (239 mm wide) for printers with a smaller bed.
7. Feet: the floor sits flat on the desk; rubber feet or a recess for them.
8. Rounded outer edges and other styling: left plain until the geometry is
   settled.
