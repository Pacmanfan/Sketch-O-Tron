# V2 layout study (start of Milestones 2 and 4)

SOT-MECH-011. This study goes as far as the verified values allow and **stops where a decision
needs a measurement**. That point is marked "**waits for M-…**" (`measurements_required.md`).
The numbers come from `gear_calculations.md`, which `build_v2.py check` generates from
`config_v2.scad`. Pictures:

* `../exports/previews/v2_reference_top.png`: the toy, the knobs, the window and the clamping
  band;
* `v2_motor_options.png`: the owned motor and V1's gears against a NEMA 14 frame at its
  smallest centre distance;
* `v2_reference_iso.png`: the CYD as built, and the sides the brief gives the connectors.

Everything magenta in the pictures rests on the **placeholder** window position.

**Status, 2026-12-07.** This study still stands. On the owner's instruction a complete
concept was then drawn with each waiting measurement filled by a stated assumption:
`concept_v2.md` (topology A, NEMA 14, 30 : 49) and `assumptions_v2.md`. Where this study says
"waits for M-…", the concept has assumed a value; the decision itself still waits.

**Status, 2026-12-08.** The owner decided the motor question: V2 uses the owned motors
(REQ-CHAT-20261208-001). The concept is redrawn with them: topology A, 37 : 49 at 43 mm, the
motors in two pods under the console. Section 1's NEMA 14 options are kept as the study they
were; they are no longer the plan.

![motor options](../exports/previews/v2_motor_options.png)

## 1. Where the motors can go (brief 5.1, 5.3)

| Topology | What it gives | Limits | Waits for |
|---|---|---|---|
| **A. In front of the toy, axis toward the user (V1)** | NEMA 14: the centre distance falls from 44 to 39.5 mm. It is about 3.3 mm closer than the owned motor could ever be, and **4.5 mm closer than V1 as built**. The single-stage ratio rises from 1.256 to **1.633** under a covered knob gear, or **2.292** with the gear bare toward the window. The motor bays are 13 mm narrower overall. There is about 20.5 mm in front of each motor for side connectors, against 12.7 | The knob gear is limited by the window corner: 49 teeth under a cover, 55 bare. The minimum centre distance is set by the toy's front edge | M-A5 (window), M-A6 (knob position), M-B (torque) |
| **B. Over the toy's front band, inboard of each knob** | The motor sits right beside its knob, so the centre distance is free | The motor then stands on or above the toy's face, so the body gets *taller*, against the brief's "slimmer". It takes the band the clamp collar wants. A 35.2 mm body plus walls needs a band about 40 mm deep; NEMA 17 does not fit a 45 mm band | M-A5, M-A9 |
| **C. Compound reduction (an idler shaft)** | Any ratio, and the motor anywhere | A second mesh (more backlash), more parts, and an idler pin (metal is allowed in V2) | M-B, M-D4 |
| **D. Beside the toy, outboard** | nothing: the knob is only about 19 mm in from the side edge [R] | It widens the machine | — |

**Leaning, not a decision:** A with modular brackets, which keeps the owned motor possible.
A compound stage (C) is the fallback if the torque needs a ratio that A cannot give.

## 2. What ratio (brief 5.3: "Do not assume that a larger reduction ratio is automatically better")

* **Resolution is not what limits the drawing.** Today one step event turns the knob 0.72°,
  about 0.064 mm *if* a knob turn is 32 mm (unverified, M-B6). The toy's own string play and
  the knob's dead zone (M-B5) are larger, and the owner judges the axis backlash below 1 mm.
  A higher ratio mainly buys **torque**.
* **The step rate caps the ratio.** To keep a drawing unit the same length, steps per unit and
  the step rate scale with the ratio. At 120 units/s:

  | Ratio | Step events/s | Where that is |
  |---|---|---|
  | up to 1.88 | 720 or less | the rate that ran without lag on the owner's 100 kHz bus |
  | up to 2.62 | 1000 or less | the provisional limit |

  Above that, something has to give:
  * the top speed comes down;
  * or the bus runs faster (400 kHz once SDA's pull-up is fixed);
  * or the drivers go to full step. That halves the events per turn but changes
    `kStepDivision` and the MS jumpers, and brings more vibration.
* **Software impact.** A new ratio needs **no code change**: `steps_per_unit_x/_y`,
  `travel_max_*` and `draw_width/_height` in the machine profile are set again (the
  calibration in `docs/PERFORMANCE.md`). The machine tests confirm it.
* **Backlash.** The gear backlash seen at the knob (0.70° today) depends on the knob gear's
  radius and the backlash allowance, not on the ratio. A compound stage adds a second mesh.
* **The rule for choosing:** the smallest ratio whose torque at the knob, at the top speed,
  meets the measured peak knob torque × a safety factor (`motor_comparison.md`, section 4),
  and that stays inside the step-rate limits above. **Waits for M-B1..B4 and M-C1/C4.**

## 3. Heights: how slim the fascia can get (brief 3.2)

In V1's topology the deck sits on top of the motor. So **the motor's length sets the
fascia's height**: deck top = motor floor + motor length + deck.

| Motor | Body length | Deck top above the table | Against the toy's face (37.2) |
|---|---|---|---|
| owned | 37.75 | 48.75 | +11.55 |
| NEMA 14, shortest candidate | 26 | 37.0 | −0.2 |
| NEMA 14, longest candidate | 39.5 | 50.5 | +13.3 |

* **The gears must still clear the face** where they reach over the knobs. A deck that low
  lets the gears sit just above the face, and the gear covers and caps come down by the same
  amount.
* **The caps are set by the shaft.** V1's caps are 39.7 mm above the face only because the
  shafts are 20 mm long. The NEMA 14 candidates have 20.5–24 mm shafts, so a shorter shaft
  (cut, or ordered) is a separate lever.
* **The floor.** V1's motors stand at 8 mm because the clamp jaws are 8 mm thick. In V2 the
  collar's bottom plate thickness sets the floor (waits for M-A10 and M-A3).

## 4. USB on the left (brief 6.1, 6.3; audit P6)

The board's micro-USB is at its **right** end as built (`cyd_flip = false`, firmware
`SOT_DISPLAY_ROTATION 270`). There are three ways to bring it out on the left:

| Option | For | Against |
|---|---|---|
| **a. Turn the board 180°** (USB end left) | the shortest route to the left side | The microSD edge then faces the toy, away from the user, which works against "SD recessed but accessible". The firmware needs `SOT_DISPLAY_ROTATION 90` (a build flag; the touch follows, a stored touch calibration must be redone) |
| **b. A short internal extension** to a panel-mount socket on the left | the user's cable plugs into a fixed socket: strain relief by construction; the CYD connector never takes a load | one more part (a right-angle plug and a panel socket); its plug body must fit the CYD's clearance envelope |
| **c. A channel** that guides the user's own cable from the CYD's right end to a left-side opening | no extra electrical parts | a cable about 90 mm longer inside the body; its bend radius and plug size set the channel; the cable must be removable without opening the body |

The brief's wording ("routed internally to a left-side exit", "strain relief") fits **b** best.
**Waits for M-E1, M-E2 and the owner's choice.**

## 5. Side connectors (brief 6.1, 6.2)

* **Left side.** The button has a 12.5 mm hole and is 25 mm deep [V]; its nut is a 16 mm
  placeholder. It must sit forward of the motor, next to the USB.
  * With the owned motor at 44 mm there is only 12.7 mm in front of it inside V1's outline:
    the front has to grow, or the button goes beside the motor.
  * With a NEMA 14 at 39.5 mm there are about 20.5 mm.
  * **Waits for M-F1 and M-E2.**
* **Right side.** The barrel jack has an 11 mm hole and is 25 mm deep [V]. It needs room for
  the adapter's plug and cable bend outside (M-F2). Its strain relief goes inside.

## 6. The clamping collar (brief section 4)

The band the brief allows runs from the toy's front edge back to the window: **45 mm deep on
the placeholder**. Inside it, the knob keep-outs are 57 mm across each with a V1-size gear
cover, which leaves about 132 mm of band between them. The collar's parts and what each needs:

* the bottom plate under the back, with the ridge (M-A10) and the thickness at several points
  (M-A3);
* the side walls (M-A1, M-A4);
* the upper locating lip on the face (M-A9);
* the rear stop at the window boundary (M-A5).

The locking options (swing hooks, quarter-turn cams, sliding rails) are compared once the
band and the face map are known. Any of them can use metal pins and inserts in V2.
**Waits for M-A1..A5, A9, A10, A12.**

## 7. Kickstand (brief section 7)

* The device has never been used tilted.
* The stand's geometry (pivot, detents, footprint) follows from the angle wanted and the
  centre of gravity.
* It must clear the side connectors' cables and the motor housings.
* **Waits for M-G1..G3, M-A11.**

## 8. Design rules carried into V2 (owner's standing preferences)

* **Smooth outside.**
  * Every outside edge of a visible part is rounded; no 90° corners.
  * No windows or slots in visible walls: V2 does not carry over revision 3's louvres.
  * Small caps get round, almost bulbous tops.
  * Snap features hide inside the walls.
* **Printable without supports.** Rounds on the bed side end in a 45° face; domes face up.
* **Every CAD change lists the printed parts whose STL changes and says which must be
  reprinted.** V2 has no printed parts yet; V1's frozen parts are checked by `build_v2.py
  check`.
* **Paths stay inside the margin** (the edges cost steps). V2's motor margin is sized for the
  edge case M-B3, not for mid-screen.
