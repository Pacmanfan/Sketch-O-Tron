# Design notes (revision 2)

What was decided, why, and what remains open. Numbers are from
`config.scad` at the time of writing; `clearance_report.md` has the current
ones.

## What changed from the first concept

| First concept | Revision 2 |
|---|---|
| GT2 belts and pulleys, bearing, floating cup | **two printed gears per axis** (herringbone since REQ-CHAT-20261125-007), nothing else |
| motors hung from raised plates, 20 mm above the floor | **motors stand on the table**, in pockets open underneath |
| tilted console, 90 mm high | **CYD flat in the deck, screen flush**, 40.75 mm above the table |
| six clips, cheeks, pads on the toy's housing | **press down onto the two knobs**, nothing else touches the toy |
| jack on the side, switch on the console | **both in the front wall** |
| 90 mm overall height | deck 40.75, gear covers 51.35, two shaft caps 62.75 |

Later changes on request: the gear covers **snap** into the deck, the motors
were first held without screws and are now **screwed to the deck** again
(four countersunk screws each), and the opening beside the screen is gone (no
outside access to micro-USB or microSD).

**Clamp addendum (REQ-CHAT-20261126-001):** the attachment is now fastened
to the toy's housing by two swing-arm clamps with cam locks
(`clamp_system.md`). This reverses two rows of the table above: the toy and
the motors are 5 mm above the table, because the hooks go under the toy's
back, and something other than the knob gears does touch the toy: the front
shoes, the side guides and the hooks. All heights below are 5 mm more than
before the addendum. Every printed part is meant for PLA or ABS.

**Screw clamps (REQ-CHAT-20261126-002):** the swing arms, cam plates, lock
levers and clamp towers proved too fragile and are gone, with their bolts,
nuts and inserts. Each side now has a printed C-clamp with a 14 mm printed
screw (`clamp_system.md`). The toy and the motors are 8 mm above the table
(the jaw under the toy is 8 mm thick), so all heights below are 3 mm more
than with the swing arms.

**Compact screw clamps (REQ-CHAT-20261126-003):** the clamp was slimmed.
The nut is 9 mm instead of 26, the riser 21 mm instead of 48, and the strip
of the main body under the screw is gone: a clip-on pressure foot stands
directly on the toy's case. The clamp frame now holds the attachment through
a side rail of the main body. The clamp was then made thinner and lower once more
(REQ-CHAT-20261126-004: 24 mm thick, margin kept for PLA only). Then the
separate nut and its window were replaced by a solid 10 mm riser with the
thread in it (REQ-CHAT-20261126-005). After the owner's first print, the
model uses the measured toy (29.0 mm, with a 2.5 mm ridge under its back),
each jaw has a pad inside that ridge so that the frame cannot tilt, and the
foot is screwed captive onto the screw's head (REQ-CHAT-20261126-006, -007).
The clamp knobs are 67.1 mm above the table (were 118), 3.7 mm below the
shaft caps. With the printed body (`727cdae`) the frames turned out not to
hold it: the frame's shoulder was 2.8 mm above the side rail and nothing
located the body along the toy's side. The body is not printed again. A
foot with an arm in the rail's notch (REQ-CHAT-20261127-001) was rejected:
now the **frame is keyed into the U** of the rail. Its key fills the U along
the toy's side (0.15 mm at each post) and stands 0.3 mm above the U's floor.
Its spine lies against the rail. The pad and the screw axis moved 1.5 to
2.2 mm inward, so that the toy is down off the pad before the key reaches
the rail (REQ-CHAT-20261128-001). Screws and feet are kept as printed.

## The stack of heights, and what sets each

The body's walls stand on the table (Z = 0).

| Level | Z | Set by |
|---|---|---|
| body bottom, underside of a released clamp frame | 0 | the table |
| motor bottom, jaw top under the toy's ridge | 8 | room for the clamp jaws under the toy (`toy_lift`); the ridge is 0.2 higher, the toy's flat back 2.7 higher on the jaws' pads |
| motor mounting face = deck underside | 45.75 | motor length (measured) |
| deck top = screen bezel | 48.75 | 3 mm deck |
| gears | 49.35 – 56.35 | the shaft only starts 2 mm above the motor face, so the gears cannot be lower |
| gear cover top | 65.91 | dome crown (revision 4): flat ceiling 2.2 mm above the gears, the dome 12 mm high over 24 mm in from the outline |
| motor shaft end | 67.75 | shaft length (measured: 20 mm above the boss) |
| shaft cap top | 76.91 | round top 11 mm above its landing on the dome's crown (revision 4) |
| top of the clamp frames | 57.1 | on the toy's front face: 6.9 mm foot, 3 mm to draw it back (the toy rises 2.5 mm over the pads), 10 mm solid riser |
| clamp knobs | 67.1 | 2 mm travel reserve and the 8 mm knob |

For comparison the toy's front face is at 37.2 (measured thickness) and its
knob tops at 48.1 (reference knob height). **The two shaft caps are the highest points and they
are there only because the motor shafts are 20 mm long**; the gears need
about 10 mm of it. Short of shortening the shafts, which is not proposed,
nothing in the design can lower them. Everything else is at 56.35 or below.

## Gear drive

* **One pinion and one knob gear per axis**, herringbone gears with involute
  teeth, module 1 (transverse), 20 degree pressure angle, 25 degree helix
  (`lib/util.scad`, `herringbone_gear`; `gear_helix` = 0 gives straight
  teeth again). Motor and knob axes are parallel.
* **Why herringbone:** the two mirrored halves push against each other, so
  the knob gear is held level and at one height by the pinion, and a tooth is
  always in contact. Whether the play at a reversal is really smaller has to
  be seen on the printed pair; `gear_backlash` is unchanged at 0.15.
* **What it costs:** a herringbone pair cannot be pushed into mesh one gear
  at a time. Pinion and knob gear are put on together, meshed, and taken off
  together.
* **The centre distance is computed, not chosen**: module x (teeth of both)
  / 2 = 44.0 mm, and the motor is placed at that distance from the knob.
* **Why not smaller:** the motor body (41.75 mm) has to stay in front of
  the toy's bottom edge, and the knob is 18.56 mm behind that edge. With the
  1 mm gap to the toy and a 2 mm wall the smallest possible distance is
  42.7 mm; 44.0 is used (tooth sum 88 at module 1).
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
* **No mesh adjustment:** the motor screw holes are round, not slots, and
  the boss bore centres the motor, so the centre distance is the printed one. Set the play with `gear_backlash`
  after printing the gear-mesh coupon.
* **Where the forces go:** the knob gear has a sleeve under its teeth that
  runs in a bore of the deck. The tooth force goes into the body there. The
  socket that grips the knob is a separate ring inside the sleeve. Both are
  one part, though, and the sleeve has 0.4 mm of play in its bore: until the
  sleeve touches the bore, the knob carries the side load too (independent
  audit, 2026-11-27). The same play lets the centre distance vary by up to
  0.4 mm, which changes the backlash.
* **What "validated" means here:** contact ratio 1.73, no undercut, and the
  two modelled gears were intersected in two rotation phases with zero
  overlap. That checks the gear geometry and the modelled centre distance.
  It does not check the real knob position, the printed tooth quality or
  the torque. The gear-mesh coupon is for the printer.

## Pinion on the shaft

The pinion's hub (18 mm diameter, 8 mm high, above the teeth) has a bore
keyed to a flat on the shaft and, on the side of the flat, a 4.0 mm hole for
an M3 threaded insert; the clamping screw bears on the flat. **Flat to
grind: 0.5 mm deep (4.5 mm across the flat) on the top 12 mm of each
shaft.** Only the hub part of the bore is keyed, so the flat does not have
to reach down to the motor. The bore through the teeth is round. If you
grind a different depth, set `motor_shaft_flat` to match.

## Motor mounting

Each motor is screwed to the underside of the deck by its face
(REQ-CHAT-20261125-006): four countersunk M3 x 6 screws from the deck top.
The heads are flush, because the pinion teeth pass over the holes; 1.4 mm of
deck is left under each head. **The hole pattern (31 x 31 mm square, M3) and
the thread depth (4 mm) are assumed values, not measured**: check them on
the motor before printing the body. The holes are plain clearance holes, so
the screws do not set the position. Around the screws the earlier screwless
location stays:

* its round **boss** sits in a close bore of the deck (0.15 mm radial
  clearance). The boss is concentric with the shaft, so this sets the gear
  centre distance;
* its square **body** sits in a square pocket with crush ribs (0.1 mm
  interference) on three sides and two stops in front, so it cannot turn or
  rock;
* the **pinion** clears the deck by 0.6 mm and has to come off before the
  motor screws can be reached.

The screws clamp the motor face to the deck, so the reaction torque no longer
depends on the ribs alone. The ribs can be loosened (`bay_rib`, `bay_clr`) if
the motor-pocket coupon shows the motor is hard to push in; the screws hold
it either way. There is still no mesh adjustment.

## Snap-fit gear covers

Each cover has three tongues that pass through slots in the deck and hook
under it: two over the toy on the far side of the knob gear, one in front of
the pinion. The hook faces are sloped, so the cover is pressed on and pulled
off by hand. The shaft caps press into the covers. The base plate and the
board keep their screws: they were not part of the request and are opened
rarely.

**Revision 4 (REQ-CHAT-20261130-001): a slide lock instead of snaps, and a
dome.** The owner found that the revision 3 cover does not clip in: it pulls
straight off, and its thin legs break. Revisions 2 and 3 show the limit of a
snap in this body. The tongue is printed standing and bends across its
layers, and the printed slots leave 3.1 mm for tongue and hook together.

* Revision 2 had a hook big enough to hold, and the tongue broke.
* Revision 3 had a tongue that did not break, and it held nothing. Its
  0.6 mm hook also had a 55 degree overhang when printed, so it did not
  come out as an edge.

Revision 4 bends nothing:

* **Legs.** Three thick, rigid legs, 1.45 to 2.1 mm in the slot and solid
  blocks into the wall above the deck. They drop through the slots with the
  cover set 1.45 mm toward the toy. Each leg's outline is what fits the
  printed slot both locked and set back, so it fits by construction.
* **Lock.** Sliding the cover toward the user carries a hook on each leg
  under the deck: 0.64 to 1.2 mm, rigid, with a flat face printed upward.
  The shaft cap's hollow fits the pinion's hub with 0.4 mm, so with the cap
  in, the cover cannot slide back off its hooks. It cannot be pulled off;
  the three legs' sections are worth about 500 N across the layers.
* **Knob gear.** The ring that held the knob gear down is gone (it hung from
  the ceiling, which cannot be printed upright). The cap's hollow now keeps
  the pinion down (0.5 mm), and the herringbone keeps the knob gear with
  the pinion. Both are required hits in the interference test.
* **Dome.** The top is a dome: a quarter ellipse rising 12 mm over 24 mm in
  from the outline, over a flat ceiling 2.2 mm above the gears. The cover
  is printed upright, so the dome needs no support. The rim stands 5 mm
  above the bed on the legs and needs supports; its underside is not seen.
  The cap sits on a landing at the crown that rises from the dome with a
  45 degree flare. The cover's top is at 65.91, 17.2 mm above the deck.
* **Checks.** The interference test checks the slide: the cover set back
  and halfway is clear of the body, the knob gear, the pinion and the clamp
  screw.

**Revision 3 (REQ-CHAT-20261129-003, superseded by revision 4): tongues that
do not break, rounded edges.** The owner's covers broke at their tongues. A tongue hangs from the
roof and is printed standing, so bending it pulls the print layers apart,
and the old tongue did that at a sharp corner: about 23 MPa across the
layers at full bend, against about 15 MPa that ABS holds across its layers.
The earlier check allowed 1.5 % strain, a value for material loaded along
its layers; it passed a tongue that broke. It now checks the stress across
the layers against `print_z_strength / strength_factor`.

| | Revision 2 | Revision 3 |
|---|---|---|
| tongue | curved, 1.4 mm, sharp root, in a window in the wall | flat, 1.6 tapering to 0.8 mm, 2 mm root fillet on the stretched face, inside the wall |
| free length to the hook | about 12.4 mm | 14.5 mm (cover 2.5 mm taller) |
| bend to pass the deck | 0.9 mm | 0.65 mm |
| hook | 0.85 mm, 45 degree face | 0.6 mm, 35 degree face (holds as firmly per unit of force) |
| stress across the layers | about 23 MPa | 9.8 MPa (limit 10 for ABS) |
| press on / pull off | 19 / 33 N | 6 / 20 N (estimates) |

The tongues sit inside the wall, so the outline has a lobe over each knob
tongue and a larger front lobe; the outside has no windows. The top edge is
rounded with a 5 mm radius that ends in a 45 degree face at the bed, the
bottom edge with 1 mm, and the opening for the cap is chamfered. The hook
follows the slot's curved edge, so it holds along its whole width and still
clears the edge everywhere at the same bend. The lobes cover the slots
completely; they stay 0.5 mm inside the printed deck's edge and do not
reach the screen corner or the clamp knobs (clearance report). The shaft
cap has a round top: part of a 15 mm sphere joined to its 26 mm body by a
4 mm round, never wider than the body, 12 mm above the cover. As on the
first caps, a 21.8 mm spigot plugs into the cover's 22 mm opening and the
body sits on the roof (REQ-CHAT-20261129-004: the first round cap, in
9020b6b, had lost the spigot and the shoulder). The cap is printed standing
on its spigot, so the opening has a 1 mm countersink that the spigot flares
into (the ledge under the body overhangs 1.1 mm), and a 1.5 mm collar under
the roof holds the spigot over 2.5 mm, more than the first caps' 2 mm.

## The knob interface

The knob gears are captive in the body (between the deck and a boss inside
each gear cover), so lowering the body puts both sockets over the knobs and
lifting it pulls them off. The two knobs locate the attachment in X, Y and
rotation. Since the clamp addendum they are no longer what holds it: the
clamps do (`clamp_system.md`), and the shoes under the ears rest on the
toy's front frame. The body keeps 1 mm from the toy's bottom edge; the
collars, rims and snap tongues under the ears stay 4.05 mm above the toy's
front face.

* **Socket:** eight fingers with a grip rib each (0.15 mm interference since
  REQ-CHAT-20261204-002; at 0.10 the gears slipped on the knobs), so
  the grip gives instead of crushing the knob. On the owner's first print
  the ribs were narrow (1.6 mm), had a square end and 0.15 mm interference,
  and some sheared off. They are now wide swells of the finger wall (about
  3 mm wide, 6 mm long) with a 1.5 mm ramp at the entry. The knob diameter
  is still a reference value: if the socket is tight again, measure the knob.
* **Bore in the deck:** the knob gear's sleeve has 0.4 mm radial clearance
  in its bore (was 0.25; the gear scraped on the first print).
* **Knob spacing:** 189.5 mm, measured by the owner several times
  (2026-11-26). The reference model gave 190.38 mm. After the first print,
  where one knob sat about 1.5 mm inward of its bore, the model used an
  estimate of 188.88 mm; bodies printed from that version have their bores
  about 0.6 mm too close together. A closed
  bore with ribs, a plain bore and a knurled bore are parameters (`knob_fit`).
* **Socket depth (REQ-CHAT-20261127-001):** the socket ends 2 mm above the
  toy's front face (`knob_floor_gap`) and is open at the top. It used to be
  placed 8 mm below the knob top, which came from the reference knob height
  and the toy's thickness. When the thickness was corrected from 31.9 to
  29.0 mm the socket moved 2.7 mm down inside the gear, and every gear
  printed before that reached only about 5 mm down the knob in the new
  body. Now the reach depends only on the toy's face, and a taller knob
  cannot lift the attachment (a knob up to 20 mm above the face fits under
  the gear cover).
* **Socket 4 mm longer (REQ-CHAT-20261204-002):** on the owner's machine the
  printed case does not sit flush on the toy's face, the gears ride higher
  with it, and the knob gears slipped on the knobs. The owner had the socket
  made 4 mm longer (`knob_socket_ext`) and the ribs tighter. With the case
  flush it would end 2 mm below the face and rub on the toy; it clears only
  while the case stands off by more than 2 mm. The grip ribs are wholly on
  the knob if it stands at least 4.8 mm above the face, plus the case's
  stand-off (reference knob: 10.9; measure it).
* **Tolerance for the toy:** a toy thicker than the model lifts the body off
  the table by the difference (the shoes stand on its face) and does not
  change how far the socket reaches. A thinner one leaves the shoes above
  its face: the body stands on the table, so the socket ends higher above
  the face by as much and grips less of the knob. (This note used to say
  neither case changes the reach; the second does, and that is what the
  owner's gears met.)
* **Stability:** the body stands on the table on its walls and is clamped to
  the toy; the shoes under the ears keep the deck from lifting when a knob is
  driven. Not tested.
* **What holds it down:** the socket friction on the knobs, and at each
  clamp the frame's key in the rail's U (0.3 mm of lift, about 0.45 when
  tightened). The clamps of `464bdf8` allowed 2.8 mm.
* **Gear covers (REQ-CHAT-20261128-001):** the slots in the printed deck
  are 1.5 mm wider than the old tongues on the side away from the barb, and
  for all three tongues that side faced the back. A cover could slide back
  about 1 mm, its 0.4 mm barbs came free, and it lifted off: the owner's
  finding. The new cover's tongues lie against the edge their barb hooks
  under (0.05 mm). The front tongue's barb faces the other way, so the three
  hold the cover in every direction. The barbs reach 0.85 mm under the deck
  with a 45 degree face: about 19 N to press on and 33 N to pull off
  (estimates). A ring inside the cover sits 0.35 mm over the knob gear's top
  face. The old 12 mm boss no longer touched the gear once the gear was made
  open at the top, which is another fault of REQ-CHAT-20261127-001.

## Flat CYD, flush screen

The deck has an opening the size of the whole LCD module (0.3 mm gap around
it) and the module sits in it with its surface level with the deck top:
nothing overlaps the screen. Four low bosses under the deck take the board's
screws; the board is screwed in from underneath before the base plate goes on.

* **How flush it really is** depends on the height of the LCD and touch
  panel above the PCB. The model uses 3.5 mm from a community model, not a
  measurement. If the real stack is taller the screen stands proud, if it is
  lower it sits in a recess: measure it, or print the bezel coupon and set
  `screen_recess`.
* **The board is screwed into M3 threaded (heat-set) inserts**
  (REQ-CHAT-20261125-007). With a flush screen the PCB is only 0.5 mm under
  the deck, so each mount is 3.5 mm deep in total: the holes are 4.0 mm wide
  and 3.1 mm deep, for **short inserts, 3 mm long**, and leave a 0.4 mm skin
  at the deck top. A longer insert does not fit; set `cyd_insert_d` and
  `cyd_insert_len` to the insert you have. Screws M3 x 4. The insert size is
  a placeholder.
* **Photoresistor:** a 3 mm light hole through the deck above it, with a
  6 mm pocket underneath that clears the part. Its position (38.8 mm from the
  board centre toward the end away from the USB connector, 14.1 mm off the
  centre line) was measured on the manufacturer's image of the bare board,
  assuming the two-pad footprint beside the corner hole is the
  photoresistor. **Check it on your board** before printing the body; the
  bezel coupon includes the hole.
* **Board orientation:** USB end on the right, photoresistor (and its light
  hole) at the left front, microSD edge toward the user. The board is not
  turned in the case; the *picture* is turned 180 degrees in the firmware
  instead (`SOT_DISPLAY_ROTATION = 270`), so that it is upright for the user
  in this orientation.
* **microSD:** the board's front edge sits in a 1.2 mm groove in the inside
  of the front wall, so the card slot's edge is 1.5 mm behind the outer face
  (it was 3.0). An opening in the wall (20 x 6 mm, flared outward) is in
  line with the slot, and a rounded finger recess (about 16 mm across,
  1.7 mm deep) is let into the outside of the wall, centred on the card, so
  it shows above and below the opening: it breaks through around the card,
  where the wall is thin, and is a dish underneath. Above the card it continues
  with the same outline into the front edge of the deck, but only 0.6 mm
  deep: the board and the screen are directly behind that strip, so the upper
  half guides a fingertip to the card and cannot give room behind it. How far an inserted card sticks out of this socket
  is still not known. Consequences: the front wall is 1.2 mm thick over the
  board's width at the board's height, the strip of deck in front of the
  screen is 1.2 mm wide, and the board goes in tilted, front edge first.
* **micro-USB:** no access from outside. To program the board in place, take
  the base plate off (four screws) and attach a plug from underneath.

## Front panel

The push-on/push-off switch (12.5 mm hole) and the barrel jack (11 mm hole)
are in the front wall, 60 mm apart, both 11.6 mm above the table, each with
its 25 mm of depth and 31 mm left behind. Their nut sizes are placeholders.

## Name label (REQ-CHAT-20261201-001)

"Sketch-O-Tron" over "3000", raised 1.0 mm on a 1.2 mm backing, glued to
the front wall. The owner prints it in two colours by height (filament change
at 1.2 mm).

- **Space.** The flat wall between the microSD finger recess (a dish 16 mm
  across, its lowest point 34.7 mm above the table) and the jack and switch
  nuts (their tops 19.7 mm above the table, 30 mm either side of the centre).
  1 mm is kept to each, and to the wall's edges (`label_clr`).
  - "Sketch-O-Tron" runs through the band between them.
  - "3000" drops into the room between the two nuts.
  - The nut sizes are still placeholders: a larger nut takes some of that room.
- **Backing.** The letters grown by 1.2 mm, every gap under 4 mm filled
  (an offset closing) and holes filled. The result is one piece whose edge
  follows the lettering, like a badge. It has no corner sharper than
  2 mm. The bed face has a 0.3 mm chamfer and the front edge a
  0.8 mm round; the letters' top edges are rounded 0.2 mm.
- **Options.** Six open-licence 1950s faces, chosen to be readable and to
  have strokes a 0.4 mm nozzle prints:
  - Lobster, Pacifico, Oleo Script Bold (scripts);
  - Shrikhand, Righteous, Racing Sans One (display).
  - **Chosen: Racing Sans One** (REQ-CHAT-20261201-002), the hot-rod italic.
    It is the label in the assembly; the others stay as options.
  - Rejected: Atomic Age (its T and r do not read as letters); Damion, Grand Hotel and Yellowtail (strokes too fine at this size).
  - The fonts and their licences are in `fonts/`.
- **Sizes.** `label_fit.py` finds, for each option, the longest
  "Sketch-O-Tron" up to 100 mm whose backing clears the keep-outs with
  0.2 mm to spare up and down. "3000" is made 0.8 times as tall and placed
  1.2 mm below. It writes the table `label_options` in `config.scad`.
- **Checks.** `build.py check` tests each option on the wall against the
  keep-outs, and the default option against the body and the clamp frame.
  A required hit proves the test is not empty: the label 2 mm higher must
  meet the keep-out.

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
| Motor bottoms on the table plane | **no longer met**, by the clamp addendum | motor bottoms and toy back are level, 8 mm above the table; the body's walls stand on the table |
| CYD centred, flat, not in a console, flush | met **in the model** | board centre X = 0, screen surface at the deck top (depends on the unmeasured LCD height) |
| Barrel jack and switch face the user | met | front wall; `detail_power` |
| Toy unmodified | met | the clamps grip the housing; nothing is glued, screwed or cut |
| Gear meshes geometrically correct | met **for the model** | computed centre distance, contact ratio, interference test; not for the real toy |
| Adequate gear clearance | met | 1 mm to the cover, 0.6 mm above the deck |
| Gear covers snap fit, motors screwed to the deck (assumed hole pattern), no opening beside the screen | met **in the model** | snap strain and slot checks, interference test; the fits themselves need the coupons |
| Stable on a flat surface | by design, **not tested** | flat bottom |
| Printable and serviceable | by design, **not tested** | print orientations without support; covers, base plate |

## Remaining decisions

1. Gear split (reduction against cover size) after the screen position and
   knob torque are known.
2. The threaded insert for the pinion hub (hole 4.0 mm, 5 mm long are
   typical values, not a selected part).
3. Whether the two shaft caps at 76.91 mm are acceptable (revision 4: on the crown of the domed cover; the clamp knobs are 9.8 mm lower).
4. Whether the base plate should snap in as well.
5. Drivers and regulator; then real mounting positions and ventilation.
6. Bed size: the main body is 252 mm wide with its ears (earlier notes said 246 or 247: wrong, they left out the rim of the ears).
7. The clamps: see "How the specification was read", "Not known", the weakest regions and the departures listed in `clamp_system.md`.
8. The main body revision 3 concept (SOT-MECH-010, REQ-CHAT-20261203-013): the
   overall direction, the microSD access (the card is about 10 mm behind the
   hood's scoop), the spear and louvres. Adopting it means printing the body again.
