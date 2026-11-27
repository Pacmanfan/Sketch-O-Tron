# The clamps: two compact printed screw clamps (V2)

Specification: `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md` (the owner's
text, verbatim), which slims the first screw clamp of
`docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md`. Requirement: SOT-MECH-007.
Model: `modules/clamp_system.scad`, parameters in `config.scad` under "Clamps".

**Status: designed and checked as geometry, not printed, not tested.** The
strength figures are estimates from typical material values. Whether the
screw turns freely and the foot clips on as intended can only be found out
by printing (`coupon_thread` first; the frame's thread is now printed lying down). The toy's width, thickness and the
shape of its side, back and front frame are reference values that still
have to be measured (`dimensions.md`).

![both clamps installed](../exports/previews/clamp_installed.png)

## How the specification was read

Two things in the previous design could be "the L-shaped block at the bottom
of the screw". This design takes it to be **the strip of the main body with
its side lip that lay between the pressure pad and the toy** (an L in the
section view): the pad pressed on that strip, not on the case. It is removed
with its pad seat. The foot now stands directly on the toy's front face.

The other candidate, the jaw and spine of the clamp frame, is **kept**: it
is what the screw presses against. Without something under the toy's back a
screw pressing down on the toy would only lift the attachment. If the jaw
was meant, this design does not do what was asked, and the mechanism needs
a different reaction point to be named.

Removing the strip took away what held the attachment: the clamp used to
squeeze strip and toy together. The frame now clamps the toy alone and holds
the attachment through a **side rail** of the main body under the frame's
shoulder (below). That rail is new; it is beside the toy, not between the
screw and the case.

## Before and after

"Previous" is the 24 mm clamp with a separate nut in a window. "Now" has the
thread cut straight into a solid riser (REQ-CHAT-20261126-005) and is drawn for
the toy's measured thickness, 29.0 mm instead of 31.9 (REQ-CHAT-20261126-006;
see "The toy's thickness").

| | first screw clamp | previous | now |
|---|---|---|---|
| Top of the knobs above the table | 117.8 mm | 79.8 mm | **69.05 mm** |
| … above the deck | 69.0 mm | 31.1 mm | 20.3 mm |
| … against the motor shaft caps (70.8 mm) | 47.0 mm above | 9.1 mm above | 1.7 mm **below** |
| Riser (the top of the frame) | 48.5 mm | 19.9 mm: 3.5 floor, 9 nut, 7 top beam | **10 mm, solid** |
| Engaged thread | 23 mm, 7.7 turns | 7.5 mm, 2.5 turns | 8.5 mm, 2.8 turns |
| Thread | 14 mm x 3 mm | same | same |
| Frame thickness (along the toy's side) | 32 mm | 24 mm | 24 mm |
| Frame height x width across the C | 98.8 x 48.6 mm | 69.8 x 47.6 mm | **59.05 x 42.7 mm** |
| Knob | 40 x 13 mm | 36 x 8 mm | 36 x 8 mm |
| Screw, end to top of knob | 68.0 mm | 37.9 mm | 30.05 mm |
| Foot | 22 x 11.6 mm pad and a key | 18 x 8 mm | 18 x 8 mm |
| Printed parts per clamp | 5 | 4 | **3** |
| Plastic per clamp (solid volume) | 110.8 cm³ | 50.5 cm³ | **39.3 cm³** (measured before the thickness change; nearly the same) |
| Frame margin at a hard twist, PLA / ABS | 2.9 / 2.0 | 2.0 / 1.4 | 2.4 / **1.7** |
| Overall width over the clamps | 274.1 mm | 268.0 mm | 268.0 mm |
| Clamp position along the toy's side | Y = 65 | Y = 61 | Y = 61 |

### Why a solid riser and not thinner pieces

The request was to thin the threaded block and to thin the top of the frame
above it to the 3.5 mm of the floor below it. Done that way it would break:
the top beam was the part that carried the whole clamping force in bending,
and at 3.5 mm its stress would be four times higher, about 33 MPa at an
ordinary 150 N, which is the yield strength of ABS.

Two separate pieces stacked on each other do not add up as one beam. One
solid piece of the same total height is far stiffer and stronger. So the
nut, its window, the floor and the top beam are replaced by **one solid
block 10 mm high with the thread cut into it**. It is half as high as the
three pieces were, has more thread engaged, and its stress is lower than the
old top beam's (18 MPa against 25 at a hard twist). The frame is now
stronger in ABS than the previous version, not weaker.

The price is in printing: see "The thread in the riser".

### The toy's thickness

The owner measured the toy at about 29.0 mm, the knobs not counted and the
ridge under its back included (2026-11-26). The model had 31.9 mm from the
reference model. With the measured value the toy's front face is 2.9 mm
lower, and so are the main body's shoes and the knob sockets.

The foot did not reach the real toy's face: the screw could go only 2 mm
past the face of the 31.9 mm toy. The screw is now 2.15 mm longer and reaches
the measured face, with the same 2 mm reserve beyond it.

The frame comes down only 0.75 mm, not 2.9. Its riser has to pass over the
main body's side rail when the frame is drawn off, and that rail's top is set
by the deck (the motors' length), not by the toy. So the riser stays at the
rail's height, and the foot gets more room to back off: 3.85 mm instead of
1.7.

## How one clamp works

![section](../exports/previews/clamp_section.png)

Section through the screw axis, seen from the user's side. Red: screw and
knob. Blue-grey: clamp frame, with the thread in its riser. Green: pressure foot. Light blue:
the main body's side rail. Pink: the toy.

* **Clamp frame** — a C around the toy's side edge. The **jaw** (8 mm) is
  under the toy's back; the frame stands on the table and the toy lies on
  the jaw. The **spine** (13 mm) stands beside the toy. The **riser** at the
  top is one solid block, 10 mm high, with the thread cut into it. There is
  no separate nut.
* **Clamp screw** — thread and a 36 mm knob in one piece. Its lower end is a
  head on a neck, with a domed end face.
* **Pressure foot** — one 18 mm disc that clips onto the head and stands on
  the toy's front face.

Force loop: screw → foot → toy (front face to back) → jaw → spine → riser →
thread → screw. The foot is directly above the jaw. The screw is in
compression. The two clamps are separate and are worked one at a time.

### How the clamp holds the attachment

The frame is fastened to the toy by the clamping force. The underside of the
riser beside the toy, the **shoulder**, lies 0.3 mm above the main body's
**side rail**. The body therefore cannot lift off the toy, and it cannot
sink because it stands on the table. Sideways and lengthways the knobs and
the side guides locate it as before.

The side rail runs along the toy's side from the lip under each ear to the
clamp, 0.75 mm from the toy. It replaces the lip under the removed strip as
the second side guide. It ends 4 mm behind the frame and has a notch, 18.8 mm long, through which the
drawn-back foot passes when a clamp is pulled off; the shoulder rests over
the rail in front of and behind that notch (2.6 mm each).

Two things are different in kind from before and worth knowing:

* The clamp itself now stays on by friction on the toy (foot and jaw), not
  by a seat in the body. A tightened screw clamp does not walk off, but
  there is no form fit against pulling it sideways.
* The body is held with 0.3 mm of play, not pressed onto the toy.

## The thread in the riser

14 mm x 3 mm, 45° flanks, rounded root, as before. 8.5 mm (2.8 turns) are
engaged when tightened; flank pressure is 2.0 MPa at 150 N and 6.0 MPa at a
hard twist (the report allows 10, a cautious assumption for wear). With the
screw turned fully back, 4.2 mm are engaged; there is no load then.

**The thread in the frame is now printed lying down**, because the frame has
to lie on its face for strength. That is the one thing this version gives
up: the roof of a lying bore sags, and over part of the circle the flanks
overhang more than 45°. Allowed for it: 0.10 mm more radial clearance in the
frame's thread (`thread_clr_lying`), 0.55 mm in all for ABS. Whether that is
right is **not known**. `coupon_thread` now prints a block with this thread
lying the same way: print it first, and expect that the thread may need the
screw run through it a few times, or `thread_clr_lying` raised.

Around the thread the riser has 5 mm of wall toward the toy and 3.65 mm
toward each face of the frame. The 45° flanks push the bore apart with a
force equal to the clamping force; those two thin walls take it across the
layers, about 2 MPa at a hard twist (limit used: 5).

### Acetone smoothing

The model is set to ABS (`print_material`), which selects the larger
clearances. Nothing in the strength figures counts on smoothing: they use
ordinary typical values for ABS. Smoothing seals the surface and can help
layers hold at the surface; how much strength it adds to a section 13 mm
thick is not something this model can state.

Two cautions. Acetone softens and rounds fine detail: keep it off the two
threads, the screw's head and neck and the inside of the foot, or the fits
modelled here will change. And parts hold solvent for some time after
smoothing and are weaker until it has left; let them air for a few days
before tightening a clamp hard.

## The foot's clip

![exploded](../exports/previews/clamp_exploded.png)

There are no springing tabs. The screw's head is 11.2 mm on an 8 mm neck,
with a 45° shoulder. The foot has a round chamber in the middle and an entry
channel from one side.

* **Unloaded**, the foot hangs on the head's shoulder. The chamber's ledge is
  1.0 mm higher than the channel's, so the hanging foot sits 1.0 mm behind
  the channel's ledge and cannot slide off.
* **Under load**, the domed end of the screw sits in a dish, 0.5 mm deep, in
  the foot's floor. It cannot slide off then either, and the dome lets the
  foot lie flat if the screw leans.
* **To take it off**, lift the foot about half a millimetre toward the screw
  (anywhere between the loaded position and 0.7 mm above it) and push it
  sideways. To put it on, do the reverse. This works with the clamp fully
  assembled, on or off the toy.

Clearance of the socket: 0.30 mm for PLA, 0.40 for ABS (`foot_clr_pla`,
`foot_clr_abs`). The latch dimensions are `foot_latch`, `foot_pass` and
`foot_dish`. With the foot off, the screw can be turned out upward: that is how the
clamp comes apart.

Not verified: that a latch of 1.0 mm and a window of 0.7 mm feel right in
the hand on a real print. Both are parameters.

## Stops

* **Turning back:** after 6.05 mm (2.0 turns) the foot meets the underside of
  the riser, 3.85 mm above the toy. Stop turning there.
* **Turning in:** 2 mm beyond the nominal position the knob meets the riser:
  room for the tolerance of the measured thickness.
* **Captive:** with the foot on, the screw cannot come out upward, and the
  knob cannot pass down.

There is no torque limiter. The limit on force is the hand on a 36 mm knob.

## Estimated loads

From `build.py check` (`clearance_report.md`). "Firm hand" is 1.5 N m on the
knob, about 450 N in the screw at a friction of 0.25.

| | at 150 N | firm hand, 450 N | limit used |
|---|---|---|---|
| Torque on the knob | 0.5 N m (28 N at the rim) | 1.5 N m | |
| Jaw bending, at the end of its fillet | 6.7 MPa | 20.3 MPa | 35 ABS (50 PLA) along the layers, divided by 1.5 |
| Spine, bending and tension | 6.2 MPa | 18.5 MPa | same |
| Riser, a cantilever from the spine | 6.0 MPa | 18.0 MPa | same |
| Thread flank pressure | 2.0 MPa | 6.0 MPa | 10 (assumed, for wear) |
| Screw core, torsion | | 4.7 MPa | 15 ABS (20 PLA) across the layers, half of it allowed |
| Screw neck, compression | 3.0 MPa | 9.0 MPa | |
| Foot on the toy | 0.8 MPa | 2.4 MPa | |
| **Screw neck, pull against the back stop** | | **10.5 MPa** | 15 ABS (20 PLA) across the layers |
| Foot lip, same pull | | 6.5 MPa | |

**Weakest regions, for ABS:**

1. **The screw's 8 mm neck**, when the screw is turned back hard after the
   foot has met the riser. It is pulled across the layers then; margin about
   1.4. It carries only compression while clamping. Stop turning when the
   foot meets the riser.
2. **The jaw at the end of its fillet**, if overtightened: margin about 1.7
   at a hard twist. Spine and riser are at 1.9.
3. **The toy.** The foot presses on the case itself, on 191 mm²: 0.8 MPa at
   150 N. The housing's strength is not known. Tighten until the toy no
   longer shifts in the clamp, not until the knob stops.

The checks now accept a margin of 1.5 for the frame (`strength_factor`; it
was 2).

Not analysed: creep, fatigue, wear of the thread and of the foot's dish, and
the fit of printed threads on a particular printer.

## Putting the attachment on

![released](../exports/previews/clamp_released.png)

1. Turn both screws back until the feet stop under the risers.
2. Lower the attachment onto the two knobs (`assembly.md`). The body stands
   on the table; the toy has to be 8 mm above the table, so lift its side a
   little for the next step.
3. Push a clamp on from each side, jaw under the toy, the foot in line with
   the notch in the side rail (the rail ends 4 mm behind the frame), until
   the spine is 0.5 mm from the rail. The toy now lies on the two jaws.
4. Turn each knob clockwise until the foot holds the toy down on the jaw.

Taking it off: turn both knobs back to the stop, pull the clamps off
sideways, lift the attachment off.

## Where this departs from the specification

| Specification | This design | Why |
|---|---|---|
| Thin the threaded block and the top of the frame to 3.5 mm | One solid riser, 10 mm, with the thread in it | see "Why a solid riser" |
| Threads that print well | The frame's thread is printed lying down | The frame must lie on its face for strength; see "The thread in the riser" |
| Remove the L-shaped block | The body's strip, lip and pad seat are removed; the frame's jaw and spine stay | see "How the specification was read" |
| Clip-on foot | A keyed socket with a latch by position, no snap | Rigid PLA does not spring far enough for a snap over an 11 mm head without thin tabs |
| No new contact points | One new feature: the side rail and the frame's shoulder over it | Something has to connect the clamp to the attachment once the strip is gone. It replaces the old lip as the side guide and does not touch the toy's face |
| Both clamps in their original positions | Y = 61 (first screw clamp 65, swing arms 56); screw axis 10 mm inside the toy's edge (was 4) | The frame must pass behind the gear cover; the foot must be wholly on the case |
| Slimmer | Thickness 32 → 24 mm, knob height 118 → 70 mm, volume −65 % | The frame keeps a factor of 1.7 at a hard twist in ABS |

## Not known

* Whether the thread printed lying down in the frame runs freely at the
  modelled clearance, and how the foot's latch feels.
* What acetone smoothing does to the fits and to the strength.
* The toy's thickness is now measured (29.0 mm, ridge included), but only
  roughly. A thicker toy lifts the main body's shoes off its face or the body
  off the table; a thinner one uses the 2 mm travel reserve.
* Whether the toy's front frame is flat for 19 mm in from its side edge
  (where the foot stands), and its back for 20 mm.
* Where the drawing screen starts: the foot ends 11 mm outside the
  placeholder opening, the riser's inner end 7.6 mm outside it and 10 mm
  above the face.
* How much force the toy's housing stands.
