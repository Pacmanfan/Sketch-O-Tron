# The clamps: two compact printed screw clamps (V2)

Specification: `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md` (the owner's
text, verbatim), which slims the first screw clamp of
`docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md`. Requirement: SOT-MECH-007.
Model: `modules/clamp_system.scad`, parameters in `config.scad` under "Clamps".

**Status (2026-11-28): new frame, not printed yet; screws and feet printed
and kept.** The owner printed the clamps of `464bdf8` and reported a good fit
on the toy (2026-11-26). Then the main body of `727cdae` was printed, and
with it the clamps **did not hold the body at all**: the frame sat loosely in
the lowered part of the body's side rail. That was the design, not the
print. The frame's shoulder hovered 2.8 mm above the rail and nothing located
the body along the toy's side. This document called it "no form fit"
instead of saying plainly that the body would move.

A "lock foot" with an arm in the rail's notch (REQ-CHAT-20261127-001) was
rejected by the owner, rightly: the frame itself should hold the body. Now
the **frame is keyed into the U** of the body's side rail, the notch between
two posts (REQ-CHAT-20261128-001). The body will not be printed again; the
new frame fits it as printed. The screws and the round pressure feet of
`464bdf8` are kept. `build.py check` verifies byte for byte that they and the
body are still the printed files (`frozen_parts.json`).

The strength figures are estimates from typical material values. The toy's
width and the shape of its side and front frame are still reference values
(`dimensions.md`).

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

"First print" is the version the owner printed first (`680a40e`, drawn for
a toy of 31.9 mm with a flat back). "Now" is drawn for the measured toy
(29.0 mm, a ridge under the back) and has a pad on each jaw and a captive
foot (REQ-CHAT-20261126-006, -007), and its frame is keyed into the body's rail
(REQ-CHAT-20261128-001). Its screw and foot are what the owner printed on
2026-11-26 (`464bdf8`).

| | first screw clamp | first print | now |
|---|---|---|---|
| Top of the knobs above the table | 117.8 mm | 69.8 mm | **67.1 mm** |
| … above the deck | 69.0 mm | 21.1 mm | 18.4 mm |
| … against the motor shaft caps (70.8 mm) | 47.0 mm above | 1.0 mm below | 3.7 mm **below** |
| Riser (the top of the frame) | 48.5 mm | 10 mm, solid | 10 mm, solid |
| Engaged thread | 23 mm, 7.7 turns | 8.5 mm, 2.8 turns | 8.5 mm, 2.8 turns |
| Thread | 14 mm x 3 mm | same | same |
| Frame thickness (along the toy's side) | 32 mm | 24 mm | 24 mm |
| Frame height x width across the C | 98.8 x 48.6 mm | 59.8 x 42.7 mm | **57.1 x 42.7 mm** |
| Opening of the C, jaw to riser | | 41.8 mm | 39.0 mm (on the pad: 36.3) |
| Jaw | flat | flat, 8 mm | 8 mm, with a 2.7 mm pad inside the toy's ridge |
| Knob | 40 x 13 mm | 36 x 8 mm | 30 x 8 mm |
| Screw, end to top of knob | 68.0 mm | 27.9 mm | 28.4 mm |
| Foot | 22 x 11.6 mm pad and a key | 18 x 8 mm side-entry clip as drawn; exported as a 3 mm disc by a bug | 18 x 6.9 mm, screwed on, captive (printed `464bdf8`, kept) |
| What holds the main body | the strip under the pad | the frame's shoulder 2.8 mm above the side rail: **it did not hold the printed body** (2026-11-27) | the frame's **key in the rail's U**: lift 0.3 mm (about 0.45 when tightened), 0.15 mm along the toy's side, spine against the rail |
| Printed parts per clamp | 5 | 3 | 3 |
| Plastic per clamp (solid volume) | 110.8 cm³ | 39.3 cm³ (foot exported as a disc) | see `exports/parts_manifest.md` |
| Frame margin at a hard twist, PLA / ABS | 2.9 / 2.0 | 2.5 / 1.7 | 2.4 / **1.7** |
| Overall width over the clamps | 274.1 mm | 268.0 mm | 268.0 mm |
| Clamp position along the toy's side | Y = 65 | Y = 61 | Y = 62 |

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

### The toy's shape, as measured

The owner measured the toy (2026-11-26): **29.0 mm thick**, knobs not
counted, ridge included (the reference model had 31.9), and **a ridge under
its back**, 2.5 mm high and 1 mm wide, 3 mm in from the edge. The model takes
the ridge to run all the way round.

* **The foot now reaches the face.** The previous screw could go only 2 mm
  past the face of a 31.9 mm toy. The frame is drawn for the measured toy:
  the C is 2.8 mm shorter, and the screw still has its 2 mm reserve.
* **The frame no longer tilts.** On a flat jaw the toy rested on its ridge,
  3.5 mm in from the edge, while the foot presses 10 mm in: the two forces
  made a couple and the frame turned until its jaw tip met the toy's back.
  Each jaw now has a **pad**, 2.7 mm high, with 45° ramps on both sides; the
  toy's flat back lies on it, directly under the screw, and the ridge stands
  0.2 mm clear of the jaw. (`464bdf8`: flat top from 7.3 to 17.3 mm in from
  the toy's edge, ridge 0.6 mm from the ramp. REQ-CHAT-20261128-001: flat top
  from 9.5 to 18.3 mm in, ridge 2.8 mm from the ramp, screw axis 11.5 mm in,
  so that the toy is down again before the frame's key reaches the rail.)
* **The price: the pad has to get past the ridge.** The frame still slides
  on and off sideways, and while the pad passes under the ridge the toy has
  to rise 2.5 mm. So the foot backs off 2.7 mm above the face (was 1.7), and
  the body's side rail is lowered where the frame crosses it, so that the
  body, which rests on the toy, can rise with it. The frame's shoulder is
  therefore 2.8 mm above the rail, not 0.3: the clamps still keep the body on
  the toy, but it can lift that far before they catch it.
* The main body's shoes and knob sockets follow the toy's face (2.7 mm lower
  than before), and the knob was made 30 mm across: it now sits below the
  top of the gear covers and has to clear them. The clamps moved 1 mm back
  (Y = 62) for the same reason.

## How one clamp works

![section](../exports/previews/clamp_section.png)

Section through the screw axis, seen from the user's side. Red: screw and
knob. Blue-grey: clamp frame, with the thread in its riser. Green: pressure foot. Light blue: the main body's side rail.
Pink: the toy.

* **Clamp frame** — a C around the toy's side edge. The **jaw** (8 mm) is
  under the toy's back; the frame stands on the table and the toy lies on
  the **pad** on top of the jaw, inside the ridge under its back. The **spine** (13 mm) stands beside the toy. The **riser** at the
  top is one solid block, 10 mm high, with the thread cut into it. There is
  no separate nut.
* **Clamp screw** — thread and a 30 mm knob in one piece. Its lower end is a
  head with a short left-hand thread on a neck, with a domed end face.
* **Pressure foot** — one 18 mm disc, screwed past that thread onto the head
  and then free on it; it stands on the toy's front face.

Force loop: screw → the foot's disc → toy (front face to back) → jaw's pad →
jaw → spine → riser → thread → screw. The disc is directly above the pad.
The screw is in compression. The two clamps are separate and are worked one
at a time.

### How the clamp holds the main body: the frame's key in the rail's U

![the key in the rail's U](../exports/previews/clamp_key.png)

Section along the toy's side through the middle of the key, seen from
outside. The body's side rail (light blue) has a **U** at each clamp: two
posts, 7.9 mm high, with an 18.8 mm notch between them. The notch is open at
the top and right through the rail's thickness. The frame (dark blue) sits
in it:

* **Key**: a block under the riser, 18.5 mm long, between the posts: 0.15 mm
  at each post (`key_y_clr`). The body cannot slide along the toy's side
  further than that. Its ends bear on the posts over 7.6 mm of height.
* **Above the floor and the posts**: the key stands 0.3 mm above the U's
  floor, and the riser's underside (the shoulders) 0.3 mm above the posts'
  tops (`key_z_clr`). The body cannot lift at a clamp further than that.
  When the screw is tightened the jaw bends a little and the frame rises off
  the toy, so the gap grows to about 0.45 mm at an ordinary tightening and
  0.8 mm at a hard twist (estimate).
* **Spine**: 0.2 mm from the rail's outer face (`spine_gap`); push the frame
  in until they touch. The other clamp does the same on the other side, so
  the body is boxed in sideways.
* **Not pressed down, on purpose.** The rail is behind the front shoes the
  body rests on. Pressing it down with more than about 19 N per side (38 N
  for both, estimate) would tip the body up at the front.

**Why the key covers only the outer 2.5 mm of the rail.** The frame still
slides on sideways, and while the jaw's pad passes under the ridge on the
toy's back, the toy and the body on it ride up 2.5 mm. A key over the whole
rail would hit the raised U long before the frame is home. So the pad moved
inward (its outer ramp now starts 6.8 mm in from the toy's edge, was 4.6).
The toy is back down for the last 3.0 mm of the frame's travel, and the key
reaches the rail only in the last 2.5 mm. The screw axis moved inward with
the pad (11.5 mm in from the toy's edge, was 10), so the clamping force
still passes through the pad. The foot now stands 2.5 to 20.5 mm in from the
edge. The jaw reaches 21 mm (was 20).

**Other changes to the frame:** the inner corner between the shoulders and
the spine has a rounded relief (0.8 mm) instead of a fillet, because the
rail's outer top edge is sharp and sits right in that corner. Its front face is 0.15 mm behind the ear (the
deck around the gear cover). The frame of `464bdf8` overlapped the ear by
0.06 mm as drawn. The frame is 24.8 mm wide along the toy's side (11.8 in
front of the screw axis, 13 behind), so it covers 2.4 mm of the front post
and 3.6 mm of the rear post.

The checks prove each stop with a pair that must collide. The body moved
0.2 mm further than each gap (up, toward the user, away from the user,
outward) must run into the frame, or `build.py check` fails. The frame is
also tested at six points of its travel as it slides on, each with the toy
and body raised as far as the pad lifts them there.

**Printing:** lying on its front face, as before. The key is narrower than
the frame, so its front face prints as an overhang about 2.5 × 8 mm, held on
two sides (riser and spine). No support needed.

## The thread in the riser

14 mm x 3 mm, 45° flanks, rounded root, as before. 8.5 mm (2.8 turns) are
engaged when tightened; flank pressure is 2.0 MPa at 150 N and 6.0 MPa at a
hard twist (the report allows 10, a cautious assumption for wear). With the
screw turned fully back, 7.0 mm are engaged; there is no load then.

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

## The foot's captive thread

![exploded](../exports/previews/clamp_exploded.png)

In the printed version the foot fell off the screw. Two faults, both in
this model:

* **A modelling bug.** The dish in the foot's floor was cut with a sphere of
  30 mm radius that was not confined to the floor, so it cut away the whole
  foot above about 1.5 mm over the dish. The exported foot was a disc about
  3 mm thick with no socket at all, and nothing in the checks noticed: the
  interference test only looks for parts that collide, and a missing socket
  collides with nothing. The dish is now cut in the floor only, and the
  check has a test that must *hit*: the screw pulled 1 mm further out of the
  hanging foot has to run into the foot's thread, or the check fails.
* **A weak design**, even had it been exported correctly: the side-entry
  clip held the head behind its ledge only while the foot hung below the
  screw by its own weight. The ledge sloped at 45°, so a light sideways
  touch would lift the foot over it, and with the clamp on its side or
  upside down the foot would slide out.

Gluing is not the answer: the foot has to stay still on the case while the
screw turns in it.

Now the screw's head carries a short **left-hand thread** (11.2 mm, pitch
2 mm, 2.6 mm long) and the foot has the matching thread in its top (2.4 mm),
with a plain chamber below it.

* **To put it on**, hold the knob and turn the foot onto the head,
  clockwise as seen from above (counter-clockwise looking at the foot from
  below), about two and a half turns, until it drops free. The head then
  spins in the chamber.
* **It cannot come off by itself**, in any position: the two threads
  overlap by 0.4 mm all the way round (ABS clearance), so only unscrewing
  takes it off. Turning the clamp back pulls the head against the foot's
  thread, and because that thread is left-handed and the clamp screw
  right-handed, that turn screws the foot further on, not off. Tightening
  pushes the head away from the thread, into the dish in the floor.
* **To take it off**, hold the knob, pull the foot gently away from the
  screw and turn it the other way.
* **Under load** the domed end sits in the dish, 0.5 mm deep, and the head
  has 0.4 mm of free play below the foot's thread, so the foot does not turn
  with the screw. The neck has 1.2 mm of radial room in the foot's thread,
  and the dome lets the foot lie flat if the screw leans.

Clearance of the foot's thread: 0.30 mm for PLA, 0.40 for ABS (`foot_clr_pla`,
`foot_clr_abs`); thread `foot_pitch`, `foot_depth`, `head_len`,
`foot_nut_len`, `foot_play`. With the foot off, the screw turns out upward:
that is how the clamp comes apart. The foot must go on with the screw
already through the frame (its head is below the riser).

Not verified: that the short thread starts easily on a real print, and that
0.4 mm of overlap holds on it. If the foot pulls off, lower `foot_clr_abs`;
if it does not start, raise it.

## Stops

* **Turning back:** after 3.05 mm (about one turn) the foot meets the
  underside of the riser, 2.7 mm above the toy. Stop turning there.
* **Turning in:** 2 mm beyond the nominal position the knob meets the riser:
  room for the tolerance of the measured thickness.
* **Captive:** with the foot on, the screw cannot come out upward, and the
  knob cannot pass down. At the back stop the pull goes through the foot's
  thread.

There is no torque limiter. The limit on force is the hand on a 30 mm knob.

## Estimated loads

From `build.py check` (`clearance_report.md`). "Firm hand" is 1.5 N m on the
knob, about 450 N in the screw at a friction of 0.25. Turned back hard
against the stop, the same torque gives about 350 N: there the head also
turns on the foot's thread, which is held against the riser (this was not
counted before, which is why the neck's figure dropped from 10.5).

| | at 150 N | firm hand, 450 N | limit used |
|---|---|---|---|
| Torque on the knob | 0.5 N m (33 N at the rim) | 1.5 N m | |
| Jaw bending, at the end of its fillet | 6.7 MPa | 20.3 MPa | 35 ABS (50 PLA) along the layers, divided by 1.5 |
| Spine, bending and tension | 6.2 MPa | 18.5 MPa | same |
| Riser, a cantilever from the spine | 6.9 MPa | 20.8 MPa | same |
| Thread flank pressure | 2.0 MPa | 6.0 MPa | 10 (assumed, for wear) |
| Screw core, torsion | | 4.7 MPa | 15 ABS (20 PLA) across the layers, half of it allowed |
| Screw neck, compression | 3.0 MPa | 9.0 MPa | |
| Foot on the toy | 0.8 MPa | 2.4 MPa | |
| Screw neck, pull against the back stop | | 6.9 MPa | 15 ABS (20 PLA) across the layers |
| **Foot's thread, same pull, shear** | | **11.0 MPa** | 0.6 x 35 ABS along the layers, divided by 1.5 |
| Foot's ring, same pull, hoop | | 7.7 MPa | 35 ABS, divided by 1.5 |

**Weakest regions, for ABS:**

1. **The frame**, if overtightened: margin about 1.7 at a hard twist, at the
   riser where it meets the spine and at the end of the jaw's fillet.
2. **The foot's thread**, when the screw is turned back hard after the foot
   has met the riser: margin about 1.9 on an estimated shear strength. If it
   strips, the foot comes off and can be printed again. Stop turning when
   the foot meets the riser.
3. **The screw's 8 mm neck**, same pull, across the layers: margin about 2.2.
4. **The toy.** The foot presses on the case itself, on 191 mm²: 0.8 MPa at
   150 N. The housing's strength is not known. Tighten until the toy no
   longer shifts in the clamp, not until the knob stops.

The checks now accept a margin of 1.5 for the frame (`strength_factor`; it
was 2).

Not analysed: creep, fatigue, wear of the thread and of the foot's dish, and
the fit of printed threads on a particular printer.

## Putting the attachment on

![released](../exports/previews/clamp_released.png)

1. Screw the feet on (above) and turn both screws back until the feet stop
   under the risers.
2. Lower the attachment onto the two knobs (`assembly.md`). The body stands
   on the table; the toy has to be about 8 mm above the table, so lift its
   side for the next step.
3. Push a clamp on from each side, jaw under the toy, the frame's key in
   line with the U in the side rail (the key's corners are chamfered to find
   it), until the spine touches the rail. On the way the pad's ramp lifts
   the toy (and the body on it) 2.5 mm over the ridge; 3 mm before the end
   the ridge drops in beside the pad, then the key slides into the U.
4. Turn each knob clockwise until the foot holds the toy down on the pad.
5. Check: lift the body at the clamp and push it along the toy's side. It
   should move no more than a few tenths of a millimetre.

Taking it off: turn both knobs back to the stop, pull the clamps off
sideways (the key leaves the U first, then the toy rides up over the pads),
lift the attachment off.

Not verified: how easily the toy rides over the pads by hand. If it sticks,
the ramps can be made flatter (they are 45°).

## Where this departs from the specification

| Specification | This design | Why |
|---|---|---|
| Thin the threaded block and the top of the frame to 3.5 mm | One solid riser, 10 mm, with the thread in it | see "Why a solid riser" |
| Threads that print well | The frame's thread is printed lying down | The frame must lie on its face for strength; see "The thread in the riser" |
| Remove the L-shaped block | The body's strip, lip and pad seat are removed; the frame's jaw and spine stay | see "How the specification was read" |
| Clip-on foot | The foot screws onto the head past a short left-hand thread and is then captive; no snap | The side-entry clip held only by the foot's weight and let it fall off; rigid PLA does not spring far enough for a snap over an 11 mm head without thin tabs |
| No new contact points | One new feature: the side rail of the body, whose U takes the frame's key | Something has to connect the clamp to the attachment once the strip is gone. The rail replaces the old lip as the side guide and does not touch the toy's face |
| Both clamps in their original positions | Y = 62 (first screw clamp 65, swing arms 56, printed version 61); screw axis 10 mm inside the toy's edge (was 4) | The frame must pass behind the gear cover and the lower knob must clear it; the foot must be wholly on the case |
| The clamp holds the attachment by a form fit | The frame's key fills the rail's U (0.15 mm at each post) and stands 0.3 mm above its floor; the spine lies against the rail. It does not press the body down | Pressing the rail down would tip the body up at the front. The key covers only the outer 2.5 mm of the rail, and the pad and screw axis moved 1.5 to 2.2 mm inward, because the toy rides 2.5 mm up over the pad while the frame slides on |
| Slimmer | Thickness 32 → 24 mm, knob height 118 → 67 mm | The frame keeps a factor of 1.7 at a hard twist in ABS |

## Not known

* The owner reports a good fit for the printed clamp on the toy
  (2026-11-26), but no details yet: whether the frame's thread runs freely
  at the modelled clearance, whether the foot's short thread starts easily
  and holds, and whether the clamp still tilts when tight.
* The new frame is not printed yet. Its fit in the U uses the model's
  values for the printed body (the owner reports the U printed square, on
  supports). A toy thicker than 29.3 mm would leave the key no room to slide
  in over the U's floor.
* Whether the toy's front frame is flat where the foot now stands, 2.5 to
  20.5 mm in from its side edge.
* Whether the ridge runs all the way round, exactly where it is, and how
  easily the toy rides over the pads when a clamp is pushed on.
* What acetone smoothing does to the fits and to the strength.
* The toy's thickness is measured (29.0 mm, ridge included), but only
  roughly. A thicker toy lifts the main body's shoes off its face or the body
  off the table; a thinner one uses the 2 mm travel reserve.
* Whether the toy's back is flat for 21 mm in from its side edge (the jaw's
  pad reaches 18.3 mm in).
* Where the drawing screen starts: the foot ends 9.5 mm outside the
  placeholder opening, the riser's inner end 6 mm outside it and 10 mm above
  the face.
* How much force the toy's housing stands.
