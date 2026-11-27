# WORK-000031: Knob spacing as measured (189.5 mm)

**Test-Run:** 20261126T232950-461522
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-26-the-knob-centre-to-centre-dist-req-chat-20261126-009.md
**Requirements:** SOT-MECH-001, SOT-MECH-005
**Evidence:** VER-000032

## Scope

The owner measured the distance between the knob centres several times on the
real toy and got about 189.5 mm (chat, 2026-11-26). The model used 188.88 mm.
That value was not a measurement: it was the reference model's 190.38 less an
estimated 1.5 mm from the first body print. The measured value replaces it.

## Implementation

- `hardware/cad/config.scad`: `knob_spacing` = 189.50 [V] (was 188.88 [R]).
  Each knob, and with it the knob gear, motor, gear cover and shoe, moves
  0.31 mm outward.
- `hardware/cad/lib/drawings.scad`: the knob spacing is labelled [V] on the
  top view.
- Documentation: `dimensions.md` (verified table, reference table, checklist),
  `design_notes.md` (knob spacing), `clearance_report.md` (regenerated).

## Tests

- `python3 hardware/cad/build.py all`: 100 checks passed, 0 failed; 53 pairs
  clear, 2 intended contacts, 1 of 1 required hits, 0 failures; all parts,
  previews and drawings regenerated. Changed numbers: main body width over
  the ears 252.50 (was 251.88); gear cover clear of the drawing screen 0.14
  (was 0.02; placeholder screen position); clamp knob clear of the gear
  cover 0.86 (was 0.93).
- t2 run 20261126T232950-461522: PASS (structure, doc integrity, invariants,
  drift).

## Regression impact and documentation

- Main body, gear covers and base plate follow the knob positions: a body
  printed from an earlier version has its bores 0.62 mm too close together
  (0.31 mm per side, most of the 0.4 mm radial clearance of the deck bore).
  Clamps are not affected (they are positioned from the toy's sides).
- Previews and drawings regenerated. Not printed or tested on the toy.

## Traceability

REQ-CHAT-20261126-009 -> SOT-MECH-001, SOT-MECH-005 -> WORK-000031 -> evidence (pending)

## Transitions

- 2026-11-27T04:25:50.604296+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-27T04:30:19.337747+00:00 active -> completed by agent-dev-20261123212513-b99e01
