# Sketch-O-Tron — Mechanical (Physical Design) Requirements

**Specification:** `docs/PHYSICAL_DESIGN_SPEC.md` (the user's physical design
prompt, kept verbatim) · **Implementation:** `hardware/cad/` (OpenSCAD) ·
**Request:** REQ-CHAT-20261124-006

These requirements cover the printable attachment only. Software behaviour is
owned by `sketch_o_tron.md`. The CAD model is at **concept stage**: every
dimension is classified in `hardware/cad/config.scad` and
`hardware/cad/documentation/dimensions.md`, and nothing is production-ready
until the placeholders are replaced by measurements.

## SOT-MECH-001 — Removable attachment, unmodified toy

The attachment mounts on the lower front portion of an unmodified Etch A
Sketch and is installed and removed without tools. No part of the design
requires drilling, cutting, gluing or fastening to the toy or its knobs, and
no part encloses the whole toy or covers its drawing screen. Retention uses
several locating surfaces and compliant clips, never one snap tab.

*Verification:* `hardware/cad/build.py check` (clearance report: clip count,
contact surfaces, screen keep-out); review of the retention module.

## SOT-MECH-002 — Layout

Both stepper motors sit below their knobs (toward the bottom edge of the toy,
never above or behind them), the left motor drives the left knob and the right
motor the right knob, the CYD is centred between the motors and tilted toward
the user by a configurable angle, and one structural bridge joins the three
sections. The model is symmetric about the centre line apart from the
connector openings.

*Verification:* clearance report (motor axis below the knob axis, CYD centre
at X = 0, tilt inside the configured range); assembly previews.

## SOT-MECH-003 — Transmission that can physically work

Each motor is connected to its knob by a modelled transmission that
accommodates the offset between motor shaft and knob axis; the driven element
is carried by the attachment so that belt or gear forces are not put on the
toy's knob; the knob coupler is a separate, replaceable part that needs no
adhesive and has an adjustable (floating) engagement depth; motor positions
are adjustable. The transmission type and its ratios are parameters.

*Verification:* clearance report (centre distance from the belt length,
coupler engagement, float travel, pulley/belt/screw clearances); render of the
drive assembly.

## SOT-MECH-004 — Electronics, power and access

The model provides a recessed bezel and PCB mounting for the CYD without
pressure on the LCD or touch surface, access to the microSD slot and the
micro-USB connector with the attachment assembled, a barrel-jack mounting, a
physical on/off switch opening, an internal electronics and wiring volume
with mounting provisions, cable routes, ventilation and removable service
covers. There is no battery compartment. No motor driver, regulator, jack or
switch model is assumed: their geometry is configurable.

*Verification:* clearance report (microSD, USB, jack and switch clearances);
previews; `documentation/hardware_requirements.md`.

## SOT-MECH-005 — No invented measurements

Every dimension in `hardware/cad/config.scad` is marked as measured by the
owner, taken from a named reference (and not checked against the physical
part), provisional placeholder, or design choice. The measurements still
needed are listed in `hardware/cad/documentation/dimensions.md`. Exports made
from unverified dimensions are labelled concept and are not presented as
production files. The reference models of the toy, the board, the motors and
the purchased parts are never part of a printable export.

*Verification:* `hardware/cad/build.py check` (every parameter line carries a
status tag; exported part files contain no reference geometry — they are
exported from the part modules only).

## SOT-MECH-006 — Parametric, renderable, printable

The design is a modular OpenSCAD project with one configuration file. Every
printed part renders without error, is exported individually, and is designed
for FDM printing in the orientation given in
`hardware/cad/documentation/print_guide.md`. Assembled, exploded and
per-subsystem views and preview images are produced by one command.

*Verification:* `python3 hardware/cad/build.py all` (renders every part and
view; fails on any OpenSCAD error or warning about invalid geometry).
