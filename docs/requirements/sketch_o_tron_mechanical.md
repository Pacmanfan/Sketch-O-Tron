# Sketch-O-Tron — Mechanical (Physical Design) Requirements

**Specification:** `docs/PHYSICAL_DESIGN_SPEC.md`, revised by
`docs/PHYSICAL_DESIGN_SPEC_REV2.md` (both are the user's texts, kept verbatim;
where they differ, revision 2 and its addendum apply) ·
**Implementation:** `hardware/cad/` (OpenSCAD) ·
**Requests:** REQ-CHAT-20261124-006 (first concept), REQ-CHAT-20261124-008 (revision 2)

These requirements cover the printable attachment only. Software behaviour is
owned by `sketch_o_tron.md`. The CAD model is at **concept stage**: every
dimension is classified in `hardware/cad/config.scad` and
`hardware/cad/documentation/dimensions.md`, and nothing is production-ready
until the placeholders are replaced by measurements.

## SOT-MECH-001 — Press-down attachment, unmodified toy

The attachment is installed by lowering it straight down onto the toy's two
knobs and removed by lifting it off, without tools. The two knob gears are
its only mounting and locating interface. Nothing clamps, clips, hooks,
straps or screws to the toy's housing, no part of the design requires any
modification of the toy or its knobs, and no part covers the drawing screen.
(Revised by revision 2: the clip and saddle retention of the first concept
is withdrawn.)

*Verification:* `hardware/cad/build.py check` (body and covers clear of the
toy in the interference test; the knob socket is the only intended contact;
screen keep-out); installation preview.

## SOT-MECH-002 — Low-profile layout on one table plane

The toy lies flat. The bottoms of both motors, the back of the toy and the
bottom of the attachment are in one plane. Both motors stand below their
knobs (toward the user), the left motor drives the left knob and the right
motor the right knob, and the CYD lies flat, screen up, centred between the
motors, with its screen surface flush with the top surface of the case. There is no raised or tilted
console. The overall height is as low as the hardware allows, and the
documentation states what sets each height.

*Verification:* clearance report (table plane, motor positions, CYD centred
and flat, heights); side, front and bottom previews.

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
