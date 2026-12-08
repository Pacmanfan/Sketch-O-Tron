# WORK-000136: V2 mechanical redesign: complete concept model on assumed values, with rendered views

**Test-Run:** 20261207T222832-49479
**Test-Run:** 20261207T222459-41608
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-07-where-are-we-on-the-mechanical-req-chat-20261207-002.md
**Requirements:** SOT-MECH-011
**Evidence:** VER-000148
**Test-Suites:** sot_cad_v2

## Scope

The owner asked (2026-12-07): "where are we on the mechanical case redesign? I want to see some
renderings. Use the measurements from before. make assumptions, make this happen."

The V2 redesign had stopped after the audit (REQ-CHAT-20261205-023) for the measurements of
`hardware/cad_v2/documentation/measurements_required.md`. This work draws the complete V2
machine as a concept model: every measured or recorded value kept, each missing one filled by a
stated assumption, with rendered views. It exports nothing to print and changes no V1 part.

Not in scope: printable files, drawings, a bill of materials, print orientation, strength
calculations, any physical validation.

## Implementation

- `hardware/cad_v2/config_v2.scad`: new status tag `[A]` (assumed for the concept); the
  concept's design values (body surface, beltline, dash at 18 degrees, hood and its locks, nest,
  motor cartridges, side coves, card recess, kickstand, modules) and the values computed from
  them. Every top-level line still carries a tag.
- `hardware/cad_v2/lib/skin_v2.scad` (new): the body as one closed surface and its split along
  the beltline into chassis and dash + hood.
- `hardware/cad_v2/lib/parts_v2.scad` (new): every part of the concept (chassis, dash, hood,
  knob gears, pinions, motor cartridges, belly hatch, kickstand, trim) and the bought parts drawn
  for reference; sections cut every part in the machine's coordinates.
- `hardware/cad_v2/assembly_v2.scad` (new): the scenes (assembled, display, open, nest,
  exploded, internals, section) and the scene "check" with 14 interference checks; reports the
  kickstand's display angle and balance and the heights above the toy's face.
- `hardware/cad_v2/build_v2.py`: accepts `[A]`; `check` builds the 8 scenes and requires each
  of the 14 intersections to be empty; new command `renders` (19 pictures, drawn at twice their
  size, cropped, soft shadow).
- `hardware/cad_v2/exports/renders/v2_*.png` (new): the 19 pictures.
- Design decisions taken on the way, each from a failed check or from the owner's brief:
  the beltline runs parallel to the dash, so that the whole roof belongs to the upper parts; the
  hood lifts straight off (two rear lugs with quarter-turn fasteners in line with one felt
  strip, two front lugs that only locate); the kickstand's hard stop is a heel behind its hinge;
  power button and USB in a cove on the left, barrel jack in a cove on the right, as the brief
  fixes them (an earlier arrangement that moved them was reverted).

## Tests

- Suite `sot_cad_v2` (`python3 hardware/cad_v2/build_v2.py check`) now also covers the concept
  model: 8 scenes build without a warning and 14 interference checks are empty (22 rows). The
  checks found and removed 11 collisions in three rounds while the model was drawn.
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- V1 (`hardware/cad/`) is not touched: its frozen parts are compared by the same check and are
  unchanged. No printed part is invalidated: nothing has to be reprinted.
- Firmware, core and UI are not touched.
- SOT-MECH-011 amended (`docs/requirements/sketch_o_tron_mechanical.md`, `requirements.txt`):
  a concept on stated assumptions is permitted by the owner's instruction; no assumed value is
  presented as measured; the concept's parts must not collide; still no printable export.
- New: `hardware/cad_v2/documentation/concept_v2.md` (the design, what the check verifies, where
  it departs from the brief, what is not modelled) and `assumptions_v2.md` (12 assumptions, each
  with the measurement that replaces it). Updated: `hardware/cad_v2/README.md`, and status notes
  in `measurements_required.md` and `layout_options.md`.

## Open with the owner

- The owned motor does not fit the concept's body (assumption A-06, `concept_v2.md` section 12):
  keep it slim and decide after the knob torque is measured, or deepen and widen the motor bays.
- The card's recess is in the front chin, about 12 mm deep; the brief prefers a pocket or a side
  opening.
- Ray-traced pictures were not made: the helper that would have downloaded Blender was refused
  by the session's permission check and that was not worked around. The pictures are OpenSCAD
  renderings.

## Traceability

REQ-CHAT-20261207-002 -> SOT-MECH-011 -> WORK-000136 -> VER-000148 (PASS; test runs 20261207T222459-41608, 20261207T222832-49479)

## Transitions

- 2026-12-08T02:07:21.509039+00:00 created in active by agent-dev-20261207205406-0a18a2
- 2026-12-08T03:33:20.590938+00:00 active -> completed by agent-dev-20261207205406-0a18a2
