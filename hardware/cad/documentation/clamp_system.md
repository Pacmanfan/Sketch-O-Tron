# The clamps: two printed screw clamps

Specification: `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md` (the owner's text,
verbatim). Requirement: SOT-MECH-007. Model: `modules/clamp_system.scad`,
parameters in `config.scad` under "Clamps". This replaces the swing arms
with cam levers of REQ-CHAT-20261126-001, which were too fragile in PLA.

**Status: designed and checked as geometry, not printed, not tested.** The
strength figures below are estimates from typical material values. The toy's
width, thickness and the shape of its side, back and front frame are
reference values that still have to be measured (`dimensions.md`).

![both clamps installed](../exports/previews/clamp_installed.png)

## What was there, and what is kept

Inspected in the previous model before anything was changed:

| Existing feature | Where | Kept? |
|---|---|---|
| Front shoe: the underside of each ear and of a strip of deck behind it lies on the toy's front frame (Z = front face) | main body | **kept**; the strip is 5 mm wider (20 mm) and carries the pad seat |
| Side guide lip under each ear, 0.75 mm from the toy's side, Y 4 to 30 | main body | **kept unchanged** |
| Second side guide surface: the inner face of the clamp tower | separate tower | the tower is gone; **replaced by a lip under the shoe strip**, part of the main body, same 0.75 mm clearance |
| Rear contact: a 3 mm hook on a swing arm under the toy's back, 12 x 22 mm | swing arm | **replaced by the jaw** of the clamp frame: 7 mm thick, 15 x 30 mm |
| Two clamp positions, one per side, behind the gear covers | Y = 56 | **kept, moved 9 mm to the rear** (Y = 65): the frame passes behind the gear cover instead of beside it |
| Toy and motors 5 mm above the table (room for the hooks) | `toy_lift` | **8 mm**: the jaw is 7 mm thick. Every height grows by 3 mm |
| Knob gears, covers, motors, CYD, front panel, base plate | | untouched |
| M4 pivot bolt, nut, washer, two M3 screws and inserts per tower, cam plate, lock lever | | **removed** |

The main body changes (strip, seat, lip, 3 mm more height), so it has to be
printed again.

## How one clamp works

![section](../exports/previews/clamp_section.png)

Section through the screw axis, seen from the user's side. Red: screw and
knob. Yellow: nut block. Blue-grey: clamp frame. Green: pressure pad, with
the purple retaining key. Light blue: the main body's shoe strip and its
side guide lip. Pink: the toy.

It is a C-clamp around the toy's side edge.

* **Clamp frame** — one thick C. Its **jaw** goes under the toy's back, its
  **spine** stands beside the toy, and its top is a closed **window** that
  holds the nut block. The frame is not fastened to the attachment; it is
  pushed on from the side.
* **Nut block** — a 30 x 30 x 26 mm block with the thread. It is pushed into
  the window from the side and cannot turn. The screw through it keeps it
  there. Tightening presses it up against the frame's top beam.
* **Clamp screw** — thread and a 40 mm hand knob with eight finger grooves,
  one piece.
* **Pressure pad** — 22 mm, on the end of the screw. The screw's end is
  slightly domed and presses on the floor of the pad's socket, so the pad
  stays still while the screw turns and can tilt a little.
* **Retaining key** — a printed fork pushed through the pad into a groove of
  the screw. It only hangs the pad on the screw.
* **Seat** — a round recess, 2 mm deep, in the top of the shoe strip. The
  pad sits in it. While the clamp is tight it cannot slide off sideways:
  that is a form fit, not friction.

Force loop: screw → pad → shoe strip → toy (front frame to back) → jaw →
spine → top beam → nut block → thread → screw. Pad, shoe, toy and jaw are in
one line (the screw axis is 4 mm inside the toy's edge), so the toy is
squeezed, not bent. The screw is in compression. Nothing of the loop passes
through the knob gears, the knobs or the CYD mounting. The two clamps are
separate and are worked one at a time.

## The thread

| | |
|---|---|
| Major diameter, pitch | 14 mm, 3 mm, single start, right-handed |
| Profile | trapezoidal with both flanks at 45°, root one full arc of 0.5 mm radius, crest flat 0.39 mm |
| Depth | 1.1 mm |
| Engagement | 23 mm tightened, at least 21.9 mm with the screw fully back (1.5 x diameter = 21) |
| Clearance | 0.35 mm radial for PLA, 0.45 for ABS (`print_material`, `thread_clr_pla`, `thread_clr_abs`) |
| Lead angle / friction angle | 4.2° / 19.5° at an assumed friction of 0.25: it holds by itself |

The 45° flanks are chosen for printing: screw and nut block are both printed
with the thread upright, and no flank overhangs more than 45°. A buttress
form with a steep loaded flank would put that flank on the overhanging side
of an upright screw. The price is a sideways force on the nut block equal to
the clamping force; the block has 7.6 mm of wall and sits between the spine
and the post of the window.

**Print `coupon_thread` first.** It is a short nut and a short screw with
the same thread. The clearance is a first value and does not transfer
between printers.

## Stops

* **Turning back:** after 4 mm (1.3 turns) the pad meets the underside of
  the nut block. The thread is still fully engaged, so the screw cannot come
  out. Stop turning there.
* **Turning in:** 6 mm beyond the nominal tightened position the knob meets
  the top of the frame. A thinner toy uses part of this.
* **Captive:** the pad is larger than the thread and cannot pass up through
  the nut block; the knob cannot pass down. The key is inside the frame's
  lower beam in every working position and cannot slide out.

There is no torque limiter. The limit on force is the hand on a 40 mm knob.

## Estimated loads

From `build.py check` (`clearance_report.md`). Material values are typical
data-sheet figures, not measured on these prints. "Firm hand" is 1.5 N m on
the knob, which gives about 450 N in the screw at a friction of 0.25.

| | at 150 N | firm hand, 450 N | limit used |
|---|---|---|---|
| Torque on the knob | 0.5 N m (25 N at the rim) | 1.5 N m | |
| Jaw bending, at the end of its fillet | 5.7 MPa | 17 MPa | 50 PLA / 35 ABS, along the layers |
| Spine, bending and tension | 4.9 MPa | 15 MPa | same |
| Top beam at the screw hole | 2.4 MPa | 7 MPa | same |
| Screw core, torsion | | 4.7 MPa | 20 PLA / 15 ABS, across the layers |
| Thread flank pressure | 0.7 MPa | 2 MPa | |
| Pad on its seat | 0.5 MPa | 1.5 MPa | |
| **Screw neck, pull against the back stop** | | **10.5 MPa** | 20 PLA / 15 ABS, across the layers |

**Weakest regions, in this order:**

1. **The neck of the screw above its end flange** (8 mm, in the key's
   groove). It carries nothing while clamping. It is pulled only when the
   screw is turned back hard against its stop, and then across the layers.
   Estimated margin about 1.9 in PLA, 1.4 in ABS.
2. **The jaw at the end of its fillet**, if the clamp is overtightened.
   Margin about 2.9 in PLA, 2 in ABS at the firm-hand force.
3. **The toy.** Its housing is thin plastic of unknown strength and is
   probably weaker than the clamp. 450 N on it is not a target. The
   attachment needs only enough force not to shift.

Frame stiffness is estimated at about 500 N/mm, so an eighth of a turn past
contact is already near 190 N if the toy did not give. Tighten until the
attachment no longer moves, not until the knob stops.

Not analysed: creep of PLA under a constant load, fatigue over many cycles,
wear of the thread, and the fit of printed threads on a particular printer.

## Putting the attachment on

![released](../exports/previews/clamp_released.png)

1. Turn both screws back until the pads are up against the nut blocks.
2. Lower the attachment onto the two knobs (`assembly.md`). The shoes rest
   on the toy's front frame. The body stands on the table; the toy has to
   come up 8 mm to meet the shoes, so lift the toy's rear edge a little or do
   this with the toy held up.
3. Push a clamp on from each side: jaw under the toy, upper part over the
   shoe strip, until the pad is over its seat. The spine then stands 1 mm
   outside the strip.
4. Turn each knob clockwise. The pad drops into the seat, the frame rises
   1 mm and the jaw comes up under the toy. Tighten gently.

Taking it off: turn both knobs back to the stop, pull the clamps off
sideways, lift the attachment off.

## Service

Everything comes apart by hand. With the clamp off the toy, turn the screw
in until the knob stops: the key's slot is then below the frame. Push the
key out, take the pad off, turn the screw out upward, slide the nut block
out of the window. Each of the five parts is replaced by printing it again.

![exploded](../exports/previews/clamp_exploded.png)

## Where this departs from the specification

| Specification | This design | Why |
|---|---|---|
| "A substantial fixed clamp body" | The frame is substantial but **not fixed** to the attachment; it is a separate part pushed on from the side | The attachment is lowered onto the knobs from above, so whatever goes under the toy has to move. With no metal, a fixed body with a moving hook needs a printed pivot or a screw in tension, both loaded across the layers. A one-piece C puts the screw in compression and the frame's load along its layers |
| Keep the swing arm's retention function | Kept: a jaw under the toy's back. The swing motion is gone; the jaw slides in | A C-frame around the toy's edge cannot swing about its own screw |
| Keep both rear locking positions | Two clamps, one per side, behind the gear covers; **9 mm further to the rear** | The frame is 32 mm wide and has to clear the gear cover |
| Keep overall dimensions unless necessary | Toy and motors 3 mm higher (8 mm); overall width 274 mm over the clamps; **the knobs are 118 mm above the table**, 47 mm above the shaft caps | The jaw thickness sets the first. The height is the stack of pad, 23 mm of thread engagement, top beam, travel reserve and knob above the shoe strip |
| No small necks at the pad | The pad hangs on an 8 mm neck of the 14 mm screw | The screw has to pass through the nut block, so its end cannot be wider than the thread's root. The neck is unloaded while clamping (see "Weakest regions") |
| Pivoting or self-aligning pad | Domed screw end in a flat socket with 0.4 mm play: the pad tilts a degree or two | A deeper joint would need a thinner neck |
| No metal hardware | None in the clamps. The motor screws, the CYD inserts and the pinion set screws elsewhere in the attachment are unchanged | "Do not modify unrelated components" |
| Positive stop against over-tightening | A travel stop (the knob on the frame), not a force limit | A printed torque limiter would be the kind of fragile feature the specification rules out |

## Not known

* Whether the printed thread runs freely at the modelled clearance.
* The toy's thickness: 1 mm more than the reference value and the jaw no
  longer fits under it with the body on the table; more than 6 mm less and
  the knob reaches its stop first.
* Whether the toy's back is flat for 15 mm in from its side edge, and its
  front frame for 20 mm.
* Where the drawing screen starts. The frame's inner end is 4.7 mm outside
  the placeholder screen opening and 12 mm above the toy's face.
* How much force the toy's housing stands.
