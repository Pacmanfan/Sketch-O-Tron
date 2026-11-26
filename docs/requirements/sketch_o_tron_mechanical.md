# Sketch-O-Tron — Mechanical (Physical Design) Requirements

**Specification:** `docs/PHYSICAL_DESIGN_SPEC.md`, revised by
`docs/PHYSICAL_DESIGN_SPEC_REV2.md` and, for the clamps,
`docs/PHYSICAL_DESIGN_SPEC_CLAMP.md` (all are the user's texts, kept verbatim;
where they differ, the later text applies) ·
**Implementation:** `hardware/cad/` (OpenSCAD) ·
**Requests:** REQ-CHAT-20261124-006 (first concept), REQ-CHAT-20261124-008 (revision 2), REQ-CHAT-20261126-001 (clamps)

These requirements cover the printable attachment only. Software behaviour is
owned by `sketch_o_tron.md`. The CAD model is at **concept stage**: every
dimension is classified in `hardware/cad/config.scad` and
`hardware/cad/documentation/dimensions.md`, and nothing is production-ready
until the placeholders are replaced by measurements.

## SOT-MECH-001 — Lowered onto the knobs, held by the clamps, unmodified toy

The attachment is installed by lowering it straight down onto the toy's two
knobs and is then fastened to the toy's housing by the two clamps of
SOT-MECH-007; it is released and lifted off without tools. The knob gears
locate the attachment on the knobs and transmit rotation only: they are not
what holds the attachment on the toy. No part of the design requires any
modification of the toy or its knobs, and no part covers the drawing screen.
(Revised by the clamp addendum, REQ-CHAT-20261126-001: revision 2 had no
retention at all; the clip and saddle retention of the first concept stays
withdrawn.)

*Verification:* `hardware/cad/build.py check` (interference test: the body
touches the toy only at the front shoes, the arms only at the hooks; screen
keep-out); installation and clamp previews.

## SOT-MECH-002 — Low-profile layout

The toy lies flat. Both motors stand below their knobs (toward the user), the
left motor drives the left knob and the right motor the right knob, and the
CYD lies flat, screen up, centred between the motors, with its screen surface
flush with the top surface of the case. There is no raised or tilted console.
The back of the toy and the bottoms of both motors are in one plane; that
plane is above the table by the thickness the clamp hooks need under the
toy's back, and the lower edge of the attachment stands on the table. The
overall height is as low as the hardware allows, and the documentation states
what sets each height. (Revised by the clamp addendum: before it, that plane
was the table itself.)

*Verification:* clearance report (planes, motor positions, CYD centred and
flat, heights); side, front and bottom previews.

## SOT-MECH-003 — All-gear drive

Each axis is driven by one printed pinion on the motor shaft and one printed
gear that fits over the toy's knob; the teeth are involute, herringbone
(REQ-CHAT-20261125-007), with the helix angle a parameter. There are no belts,
pulleys or tensioners. The centre distance follows from the gear geometry
and is fixed by the body, which centres each motor by its boss in a deck bore
and holds it with screws through the deck into the motor's face
(REQ-CHAT-20261125-006; flush heads, clear of the gears); the knob gear's tooth forces
are carried by the body and not by the knob, and module, pressure angle,
tooth counts, face width, backlash, bore and hub are parameters. The pinion
is keyed to a flat on the motor shaft and clamped by a screw in a threaded
insert in its hub. Gears are
replaceable and protected by low covers that snap into the body.

*Verification:* clearance report (centre distance and its minimum, contact
ratio, undercut, clearances, motor location and screws, snap strain); interference test of the gear pair in two
rotation phases; gear detail previews.

## SOT-MECH-004 — Electronics, power and access

The power switch and the DC barrel jack are in the front face, toward the
user. The CYD is mounted without pressure on the LCD or touch surface, by screws
into threaded inserts (REQ-CHAT-20261125-007), and a
light hole in the case sits over its photoresistor.
The microSD slot faces the user and is reachable through an opening in the
front face (REQ-CHAT-20261125-001). Outside access to the micro-USB
connector is not required (REQ-CHAT-20261124-010). Internal space, mounting provisions, cable
routes and a removable service panel are provided for drivers, regulation
and wiring; there is no battery compartment; no driver or regulator model is
assumed.

*Verification:* clearance report (front-panel parts, electronics space); front-panel and CYD detail previews.

## SOT-MECH-005 — No invented measurements

Every dimension in `hardware/cad/config.scad` is marked as given by the
owner, taken from a named reference (and not checked against the physical
part), provisional placeholder, or design choice. The measurements still
needed are listed in `hardware/cad/documentation/dimensions.md`. Exports made
from unverified dimensions are labelled concept and are not presented as
production files, and a check that rests on a placeholder says so. The
reference models of the toy, the board, the motors and the purchased parts
are never part of a printable export.

*Verification:* `hardware/cad/build.py check` (every parameter line carries a
status tag; exported part files come from the part modules only).

## SOT-MECH-006 — Parametric, renderable, printable

The design is a modular OpenSCAD project with one configuration file. Every
printed part renders without error, is exported individually, and is designed
for FDM printing in the orientation given in
`hardware/cad/documentation/print_guide.md`. The assembled, exploded,
installation, orthographic and detail views and the dimensioned sheets are
produced by one command.

*Verification:* `python3 hardware/cad/build.py all` (renders every part and
view; fails on any OpenSCAD error or warning).

## SOT-MECH-007 — Swing-arm clamps with rear locks

The attachment is fastened to the toy's housing by two independent clamps,
one at each side of the toy, as specified in
`docs/PHYSICAL_DESIGN_SPEC_CLAMP.md`:

* **Three contacts per side.** A fixed front shoe, part of the main body,
  bears on the front frame of the toy and neither touches the drawing screen
  nor loads the knob; a side guide surface bears on the toy's side; a hook on
  a swinging arm reaches under the toy's back and is pulled toward the shoe
  when the clamp is locked.
* **Arms.** Each arm is printed, swings freely between an open and a closed
  position on a metal axle (M4 assumed; configurable), and does not touch
  the gears. Printed pins are not used as axles.
* **Locks.** Each arm has its own lock, a printed cam worked by a lever,
  placed behind the gear covers and not on the top or front surface. Locking
  lifts the hook, passes a crest and comes to rest in a seat; in that state
  the arm is also held against swinging by a form fit, not by friction. It
  is released only by moving the lever back. The clamping pressure is
  adjustable without reprinting.
* **Rigid materials.** Every printed part, including all contact surfaces,
  is designed for PLA or ABS. No TPU, rubber or other soft material is used.
  Contact surfaces are broad and their edges are rounded or chamfered.
* **Loads.** The clamp carries the retention loads; the knob gears, the
  knobs and the CYD mounting carry none of them.

Where the model departs from the wording of the specification, the design
notes say so and why.

*Verification:* `hardware/cad/build.py check` (clamp checks; interference
test of the arm open, in mid swing, closed and locked, and of the lever in
both positions); the clamp previews (locked, open, underside, section,
exploded).

