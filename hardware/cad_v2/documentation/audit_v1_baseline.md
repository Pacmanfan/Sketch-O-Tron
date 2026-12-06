# V2 Milestone 1: audit of the existing prototype (V1, revision 2)

Request REQ-CHAT-20261205-023, requirement SOT-MECH-011, specification
`docs/PHYSICAL_DESIGN_SPEC_V2.md` (the owner's brief, section 2). Audited on
2026-12-05.

**What this audit is.** It is a desk audit of the CAD, the documents, the firmware and the
owner's recorded findings. Nobody looked at the printed prototype for it, and nothing was
measured or printed. Every value carries its source:

| Mark | Meaning |
|---|---|
| **[V]** | measured by the owner |
| **[O]** | observed by the owner (a fit or a behaviour, not a number) |
| **[R]** | from a third-party model, drawing or datasheet, not checked on the part |
| **[P]** | placeholder: nobody knows the real value |
| **[D]** | a design choice of V1 |
| **[F]** | a firmware value or the owner's stored machine profile |

**The one test run for this audit is a CAD check.** `python3 hardware/cad/build.py check`
passed on 2026-12-05: 121 checks, 94 pairs of parts clear, 13 of 13 required hits, and
3 of 3 printed parts unchanged. That validates the model against itself and against its
inputs. It does not validate the model against the toy.

Where the numbers come from:

* `hardware/cad/config.scad` and the generated `documentation/clearance_report.md`;
* `docs/PERFORMANCE.md` for the motor runs on the toy;
* `hardware/electrical/v3/` for the wiring;
* the firmware sources named below.

---

## 1. Component inventory

### 1.1 Printed parts (V1, revision 2)

| Part | Qty | What it does | On the machine |
|---|---|---|---|
| `main_body` | 1 | the motor pockets, the deck that frames the CYD, the ears over the knobs with the knob-gear bores, the front wall (switch, jack, card slot), the side rails with a U per clamp, and the front shoes | printed `727cdae` (2026-11-27); **frozen** |
| `clamp_screw` | 2 | 14 mm printed screw with its hand knob | printed `464bdf8`; **frozen** |
| `pressure_foot` | 2 | screws captive onto the screw's head and bears on the toy's face | printed `464bdf8`; **frozen** |
| `clamp_frame` | 2 | the C of each clamp, keyed into the U of the body's rail (REQ-CHAT-20261128-001) | the keyed frame was to be printed after 2026-11-28; **not recorded** |
| `knob_gear` | 2 | 49-tooth herringbone gear with the split socket that grips the knob | reprinted after `9f71bea` (socket 4 mm deeper, grip 0.15); used in the traces of 2026-12-05 [O] |
| `motor_pinion` | 2 | 39-tooth herringbone pinion, keyed to a flat ground on the shaft and clamped by an M3 screw in an insert | revision **not recorded** |
| `gear_cover` | 2 | domed cover with a slide lock, revision 4 (`7777675`) | revision **not recorded**: revisions 1 to 3 failed (section 4.11) |
| `pinion_cap` | 2 | round cap; it locks the cover and keeps the pinion down | **not recorded** |
| `base_plate` | 1 | the service panel and electronics carrier | printed 2026-11-25. It is 0.62 mm narrower than the current model and its screw holes are 0.3 mm off; it fits (`hardware/cad/documentation/audit.md`) |
| `name_label_racing` | 1 | "Sketch-O-Tron 3000", glued on the front wall | **not recorded** |
| test coupons | 9 | the knob fit, gear mesh, fits, motor pocket, snap, bezel, jack, switch and thread | not recorded |
| `main_body` revision 3 | — | the atomic-age concept (SOT-MECH-010) | concept only, not printed |

`frozen_parts.json` holds the hashes of the three frozen parts. `build.py check` fails if
the model would change any of them.

### 1.2 Purchased parts and electronics

| Item | What is known | Status |
|---|---|---|
| Stepper motors ×2 | NEMA 17 class: 41.75 mm square, 37.75 mm long, 22 mm × 2 mm boss, 5 mm shaft 20 mm long | dimensions [V]. **The model, step angle, holding torque, current and resistance are unknown.** The mounting holes (4 × M3 on 31 mm) are an assumption [P] that the frozen body was printed with |
| CYD ESP32-2432S028R | resistive touch, ILI9341, CH340, 4 MB flash, backlight on IO27 (the owner's board, `docs/CYD_CONFIGURATION.md`) | the board is [V] by its behaviour. Its dimensions are [R] (the manufacturer's drawing and a community stand-in model). A single micro-USB is inferred from the board variant; **its connector has not been measured** |
| MCP23017 module (A4) | I2C address 0x20 on 3.3 V, on the CYD's P3 (IO21 SDA, IO22 SCL) | wired and running (V3, ADR-000209). Its size is a typical value; the model is a placeholder (`hardware/models/mcp23017-module`) |
| A4988 carriers ×2 | STEP, DIR and ENABLE from the MCP23017; MS1 to VDD and MS2/MS3 to GND, which is half step (ADR-000210) | running. **The current limit (VREF) has not been measured** |
| LM2596 module | set to 5.00 V, through a 1N5819 into P1 VIN | from the build procedure |
| Push-on/push-off switch | 12.5 mm panel hole, 25 mm deep behind the panel | [V] hole and depth. The nut is [P] 16 mm and the DC rating is unknown |
| DC barrel jack | 11 mm panel hole, 25 mm deep behind the panel | [V] hole and depth. The nut is [P] 14 mm across flats; centre-positive polarity is not yet checked |
| Fuse, terminal strips | T2A slow-blow inline; TB1 12 V, TB2 the star ground, TB3 3.3 V | `hardware/electrical/` |
| Supply | 12 V mains adapter, at least 2 A | chosen; polarity not checked |
| Fasteners | motors: 8 × M3 × 6 countersunk into the motor face; base plate: 4 × M3 × 10 countersunk; CYD: 4 × M3 × 4 into 3 mm heat-set inserts; pinions: 2 × M3 set screw in heat-set inserts. The clamps use none | from `hardware/cad/documentation/hardware_requirements.md`. **The insert sizes are placeholders** |

### 1.3 CAD and other source files

| What | Where |
|---|---|
| V1 model: one configuration and an entry point with every part and view | `hardware/cad/config.scad` (every value tagged [V]/[R]/[P]/[D]/[C]); `main.scad` |
| Build, checks, exports | `hardware/cad/build.py` (`check`, `parts`, `views`, `drawings`); `frozen_parts.json`; `exports/parts_manifest.md` |
| The parts | `hardware/cad/modules/`: `main_bridge` (the body), `motor_mount`, `transmission`, `motor_couplers` (the knob socket), `clamp_system`, `access_panels` (covers and caps), `cyd_enclosure`, `electronics_compartment`, `power_input`, `power_switch`, `cable_management`, `name_label`, `test_coupons`, `main_body_r3` (the concept) |
| Reference objects, never exported | `hardware/cad/components/`: the toy, the CYD, the motor, the jack and the switch |
| Checks and drawings | `hardware/cad/lib/`: `report.scad` (the clearance checks), `interference.scad`, `drawings.scad` and `util.scad` (the involute and herringbone gears, the threads) |
| Design documents | `hardware/cad/documentation/`: `dimensions.md`, `design_notes.md`, `clamp_system.md`, `clearance_report.md`, `audit.md` (2026-11-28), `assembly.md`, `print_guide.md`, `hardware_requirements.md` |
| Measured motor | `hardware/models/stepper-motor/` (drawing and STL from the owner's measurements) |
| Reference downloads | `hardware/reference/esp32-2432s028/` (the CYD stand-in, the manufacturer's documents, community cases) and `hardware/reference/etch-a-sketch-33700/` (the toy model, Printables 153135) |
| Wiring, one source per revision | `hardware/electrical/` (V1), `v2/` (superseded) and `v3/` (current: `wiring.py`, `connections.md`, `pin_allocation.md`, `layout.svg`) |
| The owner's specifications, verbatim | `docs/PHYSICAL_DESIGN_SPEC.md`, `_REV2.md`, `_CLAMP.md`, `_SCREW_CLAMP.md`, `_SCREW_CLAMP_V2.md`, and now `_V2.md` |
| Build guide | `docs/build/index.html` (SOT-MECH-009) |

---

## 2. Current mechanical layout

The coordinates are V1's:

* X runs to the right and Y away from the user. Y = 0 is the toy's bottom (front) edge.
* Z runs up from the table.

![V1 assembly](../../cad/exports/previews/assembly.png)

* **The toy** lies flat, screen up, on the jaws of the two clamps. The jaws are 8 mm thick
  [D]. The toy's back ridge is 8.2 mm above the table and its front face is at 37.2 mm.
* **The body** (`main_body`):
  * It stands on the table in front of the toy, 1 mm from the toy's bottom edge.
  * It is 252.5 mm wide over the ears that reach over the knobs and 139.4 mm deep including
    the side rails. It reaches 61.4 mm in front of the toy.
  * Front shoes under the ears rest on the toy's face. Side guides and rails run along the
    toy's sides.
* **The motors** stand shaft up in pockets that are open underneath:
  * each motor is 44 mm toward the user from its knob, the left motor for the left knob;
  * the boss is centred in a deck bore (0.15 mm radial play) and held by four countersunk
    screws through the deck;
  * crush ribs stop the motor rotating;
  * the motor bottoms are 8 mm above the table, level with the clamp jaws (SOT-MECH-002).
* **The deck** is 3 mm thick and carries the gears above it. The CYD lies flat in the centre
  with its screen flush with the deck top.
* **The gear covers** (revision 4) slide-lock into slots in the deck. The shaft caps press in
  over the pinions.
* **The clamps** sit at Y = 62, behind the gear covers, one on each side. They come off
  sideways.
* **The front wall** holds the switch (X = −30) and the jack (X = +30), both 11.6 mm above the
  table. The microSD opening is above them and the name label between them.
* **The USB** cannot be reached from outside. To program the board in place, take the base
  plate off.

**The height stack** (Z above the table, from `clearance_report.md`):

| Level | Z, mm | What sets it |
|---|---|---|
| table, body bottom | 0 | |
| motor bottoms, clamp jaws | 8.0 | the clamp jaw thickness `toy_lift` [D] |
| toy's front face | 37.2 | 8.2 + the toy's thickness of 29.0 [V] |
| knob top | 48.1 | the reference knob height of 10.9 [R] |
| deck underside, the motor face | 45.75 | 8 + the motor length of 37.75 [V] |
| deck top, CYD screen | 48.75 | the 3 mm deck: **11.55 mm above the toy's face** |
| gears | 49.35 – 56.35 | the deck + 0.6, with a 7 mm face width |
| clamp knobs (tightened) | 67.10 | the foot, the draw-back room, the riser and the knob, stacked on the toy's face |
| gear-cover domes | 65.91 | the gears + a 2.2 mm ceiling + a 12 mm dome: 28.7 mm above the toy's face |
| shaft-cap tops | 76.91 | **the motor shafts are 20 mm long [V]**; the gears use about 10 mm of them |

Plan sizes: the body is 252.5 × 139.4 mm and 267.4 mm wide over the clamp frames.

---

## 3. Interfaces (brief, section 2, items 3 to 10)

### 3.1 Toy mounting and clamping (item 3)

* **Installation.** The attachment is lowered straight onto the two knobs. The knob gears
  locate it but do not hold it (SOT-MECH-001). Two independent printed screw clamps then
  hold the toy (SOT-MECH-007).
* **Contacts per side.** Each side has three:
  * the front shoe of the body, on the toy's face;
  * the side guide: a lip under the ear, 655 mm², and a rail, 576 mm², with 0.75 mm of play
    to the toy width, which is only a reference value;
  * the clamp:
    * a jaw 8 mm thick reaches 21 mm under the toy's back;
    * a pad on the jaw sits inside the measured ridge: 204 mm² flat, directly under the
      screw;
    * the 18 mm pressure foot bears on the toy's face 2.5 to 20.5 mm in from its side edge:
      191 mm².
* **How the clamp holds the body.** The clamp frame's key sits in the U of the body's rail. It
  allows 0.3 mm of lift and 0.15 mm of slide (model values; the owner reports the U printed
  square [O]).
* **Thread.** 14 mm diameter, 3 mm pitch, single start, 45° flanks, 0.45 mm radial clearance
  for ABS.
* **Estimated loads** (not measured):
  * about 150 N per side with an ordinary turn (0.5 N·m);
  * 450 N with a firm hand, which presses the toy at 2.4 MPa under the foot.
* **The toy's housing strength is not known.**

### 3.2 Motors (item 4)

* **Type.** NEMA 17 class, model unknown.
* **Dimensions** [V]: 41.75 × 41.75 × 37.75 mm body, boss Ø22 × 2 mm, shaft Ø5 mm × 20 mm
  above the boss.
* **Shaft flat.** The owner grinds it 0.5 mm deep (4.5 mm across the flat) on the top 12 mm
  [D].
* **Mounting.** The pattern is assumed to be 4 × M3 on a 31 mm square with 4 mm of thread
  [P]. **This was never measured, and the frozen body is printed with it.**
* **Orientation.** Vertical, shaft up, below the deck, cable toward the front.
* **Step angle.** 1.8° is assumed [P].

### 3.3 Gears (item 5)

| | Value | Source |
|---|---|---|
| Type | involute herringbone, 25° helix, two mirrored halves | [D] `lib/util.scad` |
| Module / pressure angle | 1.0 / 20° | [D] |
| Teeth: motor pinion / knob gear | **39 / 49** | [D] |
| Reduction (motor turns per knob turn) | **49 / 39 = 1.256** | computed |
| Centre distance | 44.0 mm, computed from the teeth. The minimum with this motor in front of the toy is 42.735 mm | computed; the knob position is [R] |
| Face width | 7 mm | [D] |
| Backlash allowance | 0.15 mm per gear at the pitch circle; 0.30 mm for the pair, which is **0.70° at the knob, about one half-step** | [D]; the real backlash is **not measured**. The owner judges the whole axis below 1 mm at the stylus [O] |
| Contact ratio / overlap | 1.73; 0.52 per helix half | computed |
| Centre-distance play | the knob gear's sleeve runs in a 38.8 mm bore with **0.4 mm radial play**. That lets the mesh open by up to 0.4 mm, which adds up to 0.68° of backlash at the knob, and lets the knob carry side load until the sleeve touches | [D]; the printed bore is not measured |
| Mesh adjustment | none: the boss in its bore fixes the centre distance as printed | [D] |

**How the ratio was chosen.** The tooth sum (88) follows from the smallest centre distance
the motor body allows in front of the toy. The split of that sum is limited by the knob
gear's cover. Against the **placeholder** window position the cover clears the window
corner by only 0.05 mm (`clearance_report.md`), so a bigger knob gear was not possible.
`design_notes.md` left the final split "after the screen position and knob torque are
measured". Neither has been measured yet.

### 3.4 The press-fit knob interface (item 6)

The socket is inside the knob gear: a split collet with 8 fingers.

| Item | Value |
|---|---|
| Finger wall | 1.6 mm |
| Slots | 1.2 mm wide and 6.55 mm long: the finger length of the gears whose fit the owner found good on 2026-11-28 [O] |
| Radial clearance on the knob | 0.25 mm |
| Grip ribs | 8 wide swells (radius 3 mm, 6 mm long, 1.5 mm lead-in) with **0.15 mm interference** since 2026-12-04 (0.10 slipped [O]) |
| Socket's lower end | set from the toy's **face**, not from the knob top: 2 mm above the face, less the owner's 4 mm extension. It ends 2 mm *below* the face if the case sits flush, and clears the face only because the printed case stands off it [O] |
| Knob diameter | 28.29 mm [R]. Not measured, but the printed sockets fit [O] |
| Bending strain of the fingers at that interference | 0.84 % (computed) |

### 3.5 CYD (item 7)

All values are [R] unless marked otherwise.

| Item | Value |
|---|---|
| PCB | 86 × 50 mm, 1.6 mm thick [P]; holes Ø3.2 on 78 × 42 mm |
| LCD module | 69.2 × 50 mm; the LCD and touch stack is 3.5 mm above the PCB (stand-in model). The screen's flushness depends on this value |
| micro-USB | on the +X short edge, 9.3 mm off the board centre, 7.8 mm wide, 2.5 mm below the PCB (stand-in model) |
| microSD socket | on the −Y long edge, from 2.6 mm before to 12.4 mm past the centre, 1.8 mm below the PCB. How far a card stands out is unknown |
| Tallest part on the back | 7 mm [P] |
| Mounting | 4 × M3 × 4 screws into 3 mm heat-set inserts in bosses under the deck. The board's front edge sits in a 1.2 mm groove in the front wall, so the card slot is 1.5 mm behind the outer face |
| Photoresistor | a light hole over its position, read from the manufacturer's board image [R] |
| Orientation | USB end to the **right**, microSD edge toward the user. The firmware turns the picture to suit: `SOT_DISPLAY_ROTATION 270` in `firmware/include/board.h` |
| Cable connectors on the board | P1 (power), P3 (I2C) and CN1 (3.3 V), all 1.25 mm 4-pin; their plugged heights are not measured |

### 3.6 MCP23017 wiring and motor control (item 8)

From `hardware/electrical/v3/`, `core/hal/mcp23017.h`, `core/motion/mcp_stepper.h` and
`core/configuration/settings.h`.

| Item | Value |
|---|---|
| Bus | the CYD's P3: IO21 SDA, IO22 SCL. Designed for 400 kHz with 2.2 kΩ pull-ups; **the owner's board runs at 100 kHz** (`cyd-i2c100`) until SDA's pull-up is fixed |
| Port A | GPA0 STEP_X, GPA1 STEP_Y, GPA2 DIR_X, GPA3 DIR_Y, GPA4 ENABLE_X, GPA5 ENABLE_Y. One OLATA write steps both axes |
| Port B | GPB4/5 limit inputs (reserved), GPB6 auxiliary input, GPB7 auxiliary output; the other pins are spare |
| Safety resistors | 4.7 kΩ pull-ups on ENABLE (drivers off by default); 10 kΩ pull-downs on STEP and DIR |
| Step size | half step, set by jumpers [F]: `kStepDivision = 2` |
| Units | 4 half-steps per drawing unit [F]: `stepsPerUnitX` and the owner's profile |
| Speeds and acceleration | default 90 and maximum 120 units/s; acceleration 400 units/s² [F] |
| Step-event limit | 1000 per second, provisional, from the bus model [F] |
| Machine profile (`docs/PERFORMANCE.md`) | `swap_xy` true (motor X turns the vertical knob); `invert_x` true; drawing area 559 × 388 units [V] = 2236 × 1552 half-steps, which is 4.45 × 3.09 knob turns; 20-unit margin |
| What has been measured on the toy | rectangles with exact step counts and no lost step at 30, 90 and 120 units/s. At 150 units/s a full-area rectangle running along the screen's edges ended about 5 mm short on motor X, although the firmware sent every step [V/O] |
| Not measured | backlash, millimetres per knob turn, the circle's true size, logic-analyzer traces |

### 3.7 Power input, switch and USB (item 9)

* **Power path.** The 12 V jack feeds the T2A fuse, then switch S1, then TB1. From TB1 it goes
  to both VMOT pins (100 µF at each driver) and to the LM2596.
* **CYD supply.** The LM2596 makes 5.0 V, which goes through a 1N5819 into the CYD's P1 VIN.
  The CYD's own regulator makes 3.3 V for the A4988 logic and the MCP23017. The grounds meet
  in a star at TB2.
* **Front panel.**
  * The switch is on the left and the jack on the right of the front wall, 60 mm apart,
    11.6 mm above the table, each with its 25 mm of depth [V].
  * Their nuts are placeholders.
  * The name label is glued between them, and the microSD opening (20 × 6 mm with a finger
    recess) is above.
* **USB.** It has no outside access, by an earlier owner decision (REQ-CHAT-20261124-010,
  SOT-MECH-004). Programming in place needs the attachment lifted off and the base plate
  removed, with a right-angle micro-USB plug.

### 3.8 Kickstand (item 10)

There is none. V1 lies flat on the table (SOT-MECH-002: "no raised or tilted console").

---

## 4. Known problems of the first prototype (item 11)

In order of discovery:

1. **The knob gears did not reach the knobs** (2026-11-27). Correcting the toy's thickness
   moved the socket inside the gear, and nobody said that the printed gears were affected.
   The socket is now set from the toy's face, and every change lists the parts it affects.
2. **The clamps did not hold the body** (2026-11-27). The frame's shoulder was 2.8 mm above
   the rail and nothing located the body along the toy's side. The fix was a key in the rail's
   U (not recorded as printed).
3. **The gear covers failed three times.**
   * Revision 1 slid back and lifted off.
   * Revision 2's snap tongues broke across their print layers.
   * Revision 3 did not latch and its legs broke.

   Revision 4 bends nothing; whether it is on the machine is not recorded.
4. **One knob sat about 1.5 mm inward of its bore** on the first body. The knob spacing was
   then measured (189.5 mm [V]).
5. **The knob gears slipped on the knobs** (2026-12-04). The printed case does not sit flush on
   the toy's face [O], so the gears ride higher. The fix was a socket 4 mm deeper and a tighter
   grip. The cause, the case standing off the face, is not measured.
6. **Lost steps at speed along the edges** (2026-12-05). At 150 units/s motor X lost about 5 mm
   between the motor and the stylus; scraping along the screen's edges adds friction. The
   owner's rule since then is that every path keeps inside the margin.
7. **Circles come out oval** (2026-12-03). The two axes have different scales at the same
   steps per unit. The machine tests that measure this (`firmware/machine_test.py`) have not
   been run.
8. **The body needed supports** at the rails' U, against the print guide (2026-11-28).
9. **The base plate** printed 0.62 mm narrower than today's model, with its holes 0.3 mm off.
   It fits.
10. **Service is awkward.** To reach the electronics, the switch, the jack, the CYD or the USB,
    the attachment has to come off the toy, be turned over and have its base plate removed. A
    motor comes out only after the cover, the pinion and four screws.
11. **The microSD** sits 1.5 mm behind the wall's face in a shallow recess (0.6 mm deep above
    the card). How far a card stands out of this socket has never been measured.

---

## 5. Where the CAD, the documents, the firmware and the prototype disagree

| # | Disagreement | Effect | Owner |
|---|---|---|---|
| D1 | **The body is located vertically twice.** In the CAD the walls stand on the table *and* the shoes rest on the toy's face (0 gap), with the toy on 8 mm jaw pads. The owner reports the printed case "not quite flush" on the face [O]. Any difference between the jaw stack plus the toy's thickness (about 29.0 mm, roughly measured) and the body's shoe height becomes a stand-off | the socket grips less of the knob: the root cause of item 5 | V2 must locate the toy by one datum (section 7, P1) |
| D2 | **The knob gear is located twice**: by the knob (socket) and by the deck bore (sleeve, 0.4 mm play). A knob spacing that differs from the bore spacing loads the knob sideways (independent audit, 2026-11-27) | wear, backlash and grip | V2 |
| D3 | **The motor holes** (31 mm, M3, 4 mm deep) are assumed [P], yet the frozen body is printed with them. Whether all eight screws went in is not recorded | unknown | measure (M-C5) |
| D4 | The header of `hardware/cad/config.scad` says "the clamp frames and screws (464bdf8)" are printed and frozen. `frozen_parts.json` freezes the **screws and pressure feet**; the frames were replaced | documentation | V1 documents |
| D5 | `hardware/cad/README.md` names SOT-MECH-001..007; the requirements now run to 010 (011 with V2) | documentation | V1 documents |
| D6 | `hardware_requirements.md` says the gear covers "snap into the deck" and the drivers and regulation are "not selected". In fact revision 4 slide-locks, and the electronics are selected (SOT-ELEC, V3). `design_notes.md` still says the knob gears are held "between the deck and a boss inside each gear cover" and lists "gear covers snap fit" as validated. `assembly.md`'s installation text says "only the cover's snaps and the pinion's mesh hold it down" | stale text from before revision 4 | V1 documents |
| D7 | `audit.md` (2026-11-28) describes cover tongues and barbs (revisions 2 and 3) | historical since revision 4 | V1 documents |
| D8 | The millimetres per unit (0.255 mm, `docs/PERFORMANCE.md`) rest on an **unverified** 32 mm per knob turn and a 1.8° step angle. The firmware's 4 half-steps per unit is a convention, not a calibration of length | linear accuracy unknown; the oval circles | measure (M-B6) |
| D9 | `SOT_DISPLAY_ROTATION 270` (firmware) is tied to the CYD lying USB-end-right (`cyd_flip = false` in the CAD). The two agree today. **V2's left-side USB conflicts** if the board is turned (section 7, P6) | firmware build flag | V2 decision |
| D10 | The electronics modules are not modelled. `hardware/electrical/layout.svg` uses typical sizes marked "check" | the electronics space is not proven | measure (M-F3) |
| D11 | The revision 3 body concept has horizontal louvres (slots) in the motor-bay walls. The owner's standing preference is no windows or slots in visible walls | concept conflicts with a preference | V2 exterior |
| D12 | `print_material = "ABS"` sets the clamp clearances. Which material the printed parts are actually in is not recorded | fits | ask the owner (M-H1) |
| D13 | Requirements against the brief: SOT-MECH-002 (flat, no tilt), SOT-MECH-004 (front switch and jack, no outside USB) and SOT-MECH-007 (printed clamps, no metal) contradict the V2 brief | recorded in SOT-MECH-011: superseded when V2 is adopted | owner |
| D14 | **The frozen-part check depends on the OpenSCAD build.** `frozen_parts.json` holds byte hashes of the STLs exported by the development build (OpenSCAD 2025.11.27). On 2026-12-05 that AppImage moved from the Desktop to `~/Applications` (AppImageLauncher). V1's lookup then found the stable `OpenSCAD.AppImage` (2025.02.11), and with it all three frozen parts read CHANGED, although no file had changed. With `OPENSCAD=` pointing to the development build they read unchanged | V1's `build.py check` fails on this machine unless `$OPENSCAD` is set; a hash cannot tell a changed part from another OpenSCAD build | V1 tooling: compare the geometry (or record the OpenSCAD version) rather than the bytes. `build_v2.py` prefers the development build |

---

## 6. What works and should be kept

* **The toy is not modified**: everything clamps or grips.
* **A press-fit knob socket set from the toy's face**, with an 8-finger split collet and wide,
  ramped grip ribs. It holds the knob since 2026-12-04 [O]. The brief asks to keep this
  interface where practical.
* **The all-gear herringbone drive** at module 1:
  * the centre distance is computed from the teeth;
  * the herringbone keeps the knob gear level and at height with no thrust part;
  * 39 and 49 share no factor, so the wear spreads;
  * the teeth print without support (65° flank overhang).
* **Motor centring by the boss in a close bore**, with screws for the reaction torque; the
  pinion is keyed to a ground flat and clamped through an insert.
* **Gear cover revision 4**: nothing bends, it is located by rigid legs and locked by the cap,
  and its domed, smooth exterior matches the owner's style.
* **The CYD lies flat with its screen flush**, held without pressure on the glass, by screws
  into heat-set inserts.
* **The V3 electronics**:
  * the CYD is wired only at its connectors;
  * the MCP23017 drives STEP, DIR and ENABLE, with pull resistors for a safe start;
  * the ground is a star.

  The traces have exact step counts and no lost steps at 120 units/s inside the margin.
* **The CAD discipline**:
  * every value is tagged;
  * the checks include required collisions;
  * the frozen printed parts are protected by hashes;
  * a manifest lists every STL.

  V2 keeps all of it (`hardware/cad_v2/build_v2.py`).
* **The atomic-age direction** of the revision 3 concept (hood, swept corners, spear, rolled
  edges) is a starting point the owner has already seen. The louvres are the exception (D11).

---

## 7. Problems V2 must address

| # | Problem | Evidence | V2 direction (the brief) | Blocked by |
|---|---|---|---|---|
| P1 | The toy is located vertically by two datums. The case stands off, the sockets ride high and the gears slipped | D1, item 5 | the collar locates the toy's face against one upper lip; the bottom plate supports it; the knob gear is located by one feature | M-A1..A10, M-D2 |
| P2 | The clamping force goes through two small feet and two jaws (about 200 mm² each). The housing's strength is unknown | 3.1 | a perimeter collar from the front edge to the window, with distributed load and positive stops | the window boundary M-A5, the toy outline M-A1..A4, the face map M-A9 |
| P3 | **The front fascia is thick.** The deck is 11.55 mm above the toy's face because the motor is 37.75 mm long. The covers rise 28.7 mm and the caps 39.7 mm above the face because the shafts are 20 mm long | section 2 | a shorter motor or a shorter shaft and a lower deck. A 20 mm NEMA 14 would put the motor-set deck 6.2 mm *below* the face (`gear_calculations.md`, section 5) | the motor choice (M-B, M-C) |
| P4 | The torque margin is unknown. Steps are lost at 150 units/s at the edges. The ratio of 1.256 is close to the single-stage ceiling of this layout: 1.32 with the owned motor and a covered 49-tooth gear | 3.3; `gear_calculations.md`, section 3 | NEMA 14 in front of the toy reaches about 1.63 with a covered gear and 2.29 bare; a compound stage goes further | the knob torques M-B1..B5, the motor ratings M-C1..C4, the window M-A5 |
| P5 | Backlash is not measured; there is no mesh adjustment; the sleeve has 0.4 mm of play | 3.3 | a controlled mesh on modular brackets | M-D4, M-D5 |
| P6 | **USB**: the CYD's connector is at the right end as built. The brief wants it on the left, routed internally, with strain relief | 3.5, D9 | turn the board, add a panel-mount extension, or route a channel to the left (`layout_options.md`) | M-E1, M-E2, an owner decision |
| P7 | The switch and jack are in the front face. The brief wants the button on the left, forward of the motors, and the jack on the right | 3.7 | side walls. With the owned motor there is only 12.7 mm in front of it, less than the switch nut; with NEMA 14 there is about 20.6 mm (`gear_calculations.md`, section 6) | M-F1, M-F2 |
| P8 | The microSD sits too near the surface, the recess is shallow, and the card's protrusion is unknown | 3.5, item 11 | a recessed pocket | M-E3 |
| P9 | There is no kickstand, and the device has never been used tilted | 3.8 | a folding rear stand with detents | M-G1..G4 |
| P10 | The electronics modules and cables are not modelled; there are no connector-clearance envelopes | D10 | model the modules and the plug envelopes | M-E4, M-F3 |
| P11 | Service needs the attachment off the toy and the base plate open | item 10 | separate service paths for the toy, the motors and the electronics | design |
| P12 | The motor identity, current and temperature are unknown | 1.2 | a motor comparison | M-C1..C4, M-C7 |
| P13 | Stale V1 documentation | D4–D7 | correct it in V1 (not part of V2) | none: a separate small change |

---

## 8. Measurements required

The full list, with where to measure, which tool and which decision each one unblocks, is
`measurements_required.md`. The first ones to take:

1. **The drawing window boundary** (M-A5): from the front edge and from each side edge. It sets
   the clamp's rear boundary, the largest knob gear and whether a NEMA 14 fits in the front band.
2. **The knob torques** (M-B1..B5): breakaway, running, at the edges and after a reversal, per
   knob and direction. Use a luggage scale on a string around a drum of known radius.
3. **The owned motors** (M-C1, M-C4): the label or model, and each driver's VREF.
4. **The toy's outline and knobs** (M-A1..A4, A6, A7): width, depth, thickness at several
   points, side profile, knob position, diameter and height.
5. **The case stand-off on the face** (M-D2) and **the backlash** (M-D4).
6. **The CYD's USB connector and the owner's cable plug** (M-E1, M-E2); **the switch and jack
   nuts and the adapter's plug** (M-F1, M-F2).
7. **The machine's mass and centre of gravity, and the display angle wanted** (M-G1, M-G2).
8. **The printer's bed size, the material and its shrinkage** (M-H1).

---

## 9. What has and has not been validated

| Kind | State |
|---|---|
| CAD validation | V1: `build.py check` PASS (2026-12-05, this audit). V2: `build_v2.py check` PASS. It covers the tags, the values mirrored from V1, the firmware values, the calculations, the reference renders, that no part is printable and that the V1 frozen parts are unchanged |
| Calculation or simulation | `gear_calculations.md`: the ratio, resolution, step rates and layout limits, from the values above. No torque calculation is possible yet |
| Printed fit tests | none for V2 (no part exists) |
| Physical tests | none for V2. The V1 runs on the toy are the owner's (`docs/PERFORMANCE.md`) |
