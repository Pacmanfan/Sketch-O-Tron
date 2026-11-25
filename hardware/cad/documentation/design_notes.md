# Design notes (revision 2)

What was decided, why, and what remains open. Numbers are from
`config.scad` at the time of writing; `clearance_report.md` has the current
ones.

## What changed from the first concept

| First concept | Revision 2 |
|---|---|
| GT2 belts and pulleys, bearing, floating cup | **two printed spur gears per axis**, nothing else |
| motors hung from raised plates, 20 mm above the floor | **motors stand on the table**, in pockets open underneath |
| tilted console, 90 mm high | **CYD flat in the deck**, 41.75 mm above the table |
| six clips, cheeks, pads on the toy's housing | **press down onto the two knobs**, nothing else touches the toy |
| jack on the side, switch on the console | **both in the front wall** |
| 90 mm overall height | deck 41.75, gear covers 52.35, two shaft caps 62.75 |

## The stack of heights, and what sets each

Everything stands on the table (Z = 0).

| Level | Z | Set by |
|---|---|---|
| motor bottom, toy back, body bottom | 0 | requirement: one plane |
| motor mounting face = deck underside | 37.75 | motor length (measured) |
| deck top = screen bezel | 41.75 | 4 mm deck: the motors hang from it, the screw heads are sunk in it |
| gears | 42.35 – 49.35 | the shaft only starts 2 mm above the motor face, so the gears cannot be lower |
| gear cover top | 52.35 | 1 mm air, 2 mm roof |
| motor shaft end | 59.75 | shaft length (measured: 20 mm above the boss) |
| shaft cap top | 62.75 | 1 mm air, 2 mm roof |

For comparison the toy's front face is at 31.9 and its knob tops at 42.8
(reference values). **The two shaft caps are the highest points and they
are there only because the motor shafts are 20 mm long**; the gears need
about 10 mm of it. Short of shortening the shafts, which is not proposed,
nothing in the design can lower them. Everything else is at 52.35 or below.

## Gear drive

* **One pinion and one knob gear per axis**, involute spur gears, module 1,
  20 degree pressure angle (`lib/util.scad`, `gear2d`). Motor and knob axes
  are parallel.
* **The centre distance is computed, not chosen**: module x (teeth of both)
  / 2 = 44.0 mm, and the motor is placed at that distance from the knob.
* **Why not smaller:** the motor body (41.75 mm) has to stay in front of
  the toy's bottom edge, and the knob is 18.56 mm behind that edge. With the
  1 mm gap to the toy, a 2 mm wall and the adjustment travel the smallest
  possible distance is 43.7 mm. The tooth sum must therefore be at least 88
  at module 1.
* **39 : 49 teeth (1.26 : 1)** is the default. The tooth sum is fixed by
  the centre distance, so the choice is only how to split it. A larger
  reduction means a larger gear over the knob, and the knob sits in the
  corner of the toy next to the drawing screen:

  | Teeth | Reduction | Knob gear cover radius |
  |---|---|---|
  | 39 : 49 | 1.26 | 28.5 |
  | 35 : 53 | 1.51 | 30.5 |
  | 29 : 59 | 2.03 | 33.5 |

  With the **placeholder** screen position the first clears the screen
  corner by 0.3 mm and the others cover it. Once the real screen position
  and the knob torque are measured, pick the largest gear that stays clear.
  39 and 49 share no factor, so wear spreads evenly.
* **Mesh adjustment:** the motor's four screws and its boss sit in slots,
  +/- 0.8 mm toward the knob.
* **Where the forces go:** the knob gear has a sleeve under its teeth that
  runs in a bore of the deck. The tooth force goes into the body there. The
  socket that grips the knob is a separate ring inside the sleeve, so the
  knob sees torque, not the gear's side load.
* **What "validated" means here:** contact ratio 1.73, no undercut, and the
  two modelled gears were intersected in two rotation phases with zero
  overlap. That checks the gear geometry and the modelled centre distance.
  It does not check the real knob position, the printed tooth quality or
  the torque. The gear-mesh coupon is for the printer.

## Press-down mounting

The knob gears are captive in the body (between the deck and a boss inside
each gear cover), so lowering the body puts both sockets over the knobs and
lifting it pulls them off. The two knobs fix the attachment in X, Y and
rotation; the table carries it. The body keeps 1 mm from the toy's bottom
edge and the deck stays 0.85 mm or more above the toy's front face: nothing
else touches the toy.

* **Socket:** eight fingers with a short grip rib each (0.15 mm
  interference), so the grip gives instead of crushing the knob. A closed
  bore with ribs, a plain bore and a knurled bore are parameters (`knob_fit`).
* **Tolerance for the toy:** 2 mm between knob top and socket ceiling. A
  toy that is more than 2 mm thicker than the model (or a taller knob)
  would lift the attachment off the table; a thinner toy only reduces the
  engagement.
* **Stability** is by weight (the two motors stand directly on the table;
  their weight has not been measured) and the two sockets. No additional stabiliser was added. If testing
  shows the rear of the deck lifting when a knob is driven hard, the smallest
  addition would be two felt dots under the ears, resting on the toy's front
  face; they are not in the model.
* **Limit worth knowing:** nothing holds the attachment down except its
  weight and the socket friction, by design.

## Flat CYD

The deck is the bezel: an opening for the active area, a pocket for the LCD
module under it, four bosses for the board's screws. The screen is 1.5 mm
below the deck top. The board is screwed in from underneath before the base
plate goes on.

* **micro-USB** points sideways at a motor, as in the first concept. An
  opening in the deck beside the screen lets a plug be put in from above
  without adding height; 25.8 mm is free between the board edge and the
  motor pocket wall, enough for a right-angle plug or a short straight one.
  `cyd_flip` moves the opening to the other side of the screen.
* **microSD:** no access, as specified.

## Front panel

The push-on/push-off switch (12.5 mm hole) and the barrel jack (11 mm hole)
are in the front wall, 60 mm apart, both 11.6 mm above the table, each with
its 25 mm of depth and 31 mm left behind. Their nut sizes are placeholders.

## Electronics

Under the board: 142.8 x 56 x 26 mm between the base plate and the board's
components (whose height is a placeholder), minus the switch and jack at the
front. Nothing is shaped for a particular driver: the base plate has a 10 mm
grid of pilot holes and is the service panel, flush with the bottom. No
battery space.

## Validation against the revision's checklist

| Requirement | Result | How it is shown |
|---|---|---|
| No belts or pulleys | met | none in the model; `transmission.scad` holds only the two gears |
| Both axes use printed gears | met | `knob_gear`, `motor_pinion`, two of each |
| Removable gear interface on each knob | met | socket in the knob gear, press on / lift off |
| Motors below their knobs | met | motor axis 44 mm toward the user from the knob |
| Motor bottoms on the table plane | met | `deck_z = motor_len`, pockets open underneath; `view_side`, `view_bottom` |
| CYD centred, flat, not in a console, about flush | met | board centre X = 0, screen 1.5 mm below the deck |
| Barrel jack and switch face the user | met | front wall; `detail_power` |
| Toy unmodified | met | nothing is fastened to it |
| Gear meshes geometrically correct | met **for the model** | computed centre distance, contact ratio, interference test; not for the real toy |
| Adequate gear clearance | met | 1 mm to the cover, 0.6 mm above the deck |
| Stable on a flat surface | by design, **not tested** | flat bottom, motors on the table |
| Printable and serviceable | by design, **not tested** | print orientations without support; covers, base plate |

## Remaining decisions

1. Gear split (reduction against cover size) after the screen position and
   knob torque are known.
2. Pinion fixing: a set screw on a round shaft is the weak point; if the
   shafts have a flat, set `motor_shaft_flat`.
3. Whether the two shaft caps at 62.75 mm are acceptable.
4. micro-USB: opening as modelled, or a panel extension to the front wall.
5. Drivers and regulator; then real mounting positions and ventilation.
6. Bed size: the main body is 247 mm wide with its ears.
