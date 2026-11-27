# WORK-000028: Toy thickness as measured (29.0 mm); clamp screw reaches the real face

**Test-Run:** 20261126T212301-4048239
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-26-the-etch-a-sketch-measures-abo-req-chat-20261126-006.md
**Requirements:** SOT-MECH-005, SOT-MECH-007
**Evidence:** VER-000029

## Scope

The owner measured the toy at about 29.5 mm, then, after measuring several
times, about 29.0 mm with the ridge under its back included (answers in chat,
2026-11-26). The model used 31.9 mm from the reference model, so the screw
and foot stopped short of the real face. The owner's ~5 mm was an estimate;
the owner chose to set the measured thickness. The ridge itself and the foot's
retention are REQ-CHAT-20261126-007.

## Implementation

- `hardware/cad/config.scad`: `eas_t` = 29.00 [V]. The riser underside is now
  `max(z_face + foot_h + foot_back, zf_shoulder)`: the riser passes over the
  body's side rail when a frame is drawn off, and that rail's top is set by the
  deck, so the frame comes down only 0.75 mm; the extra room goes to backing
  the foot off (3.85 mm). New `foot_room`; the rail notch floor follows it.
- `hardware/cad/lib/report.scad`: wording (thickness measured, not reference).
- `hardware/cad/lib/drawings.scad`: the toy's thickness is labelled [V].
- Documentation: `clamp_system.md` (new section "The toy's thickness", table,
  stops, not known), `dimensions.md` (verified table, checklist),
  `clearance_report.md` (regenerated).

## Tests

- `python3 hardware/cad/build.py check`: 93 checks passed, 0 failed; 53 pairs
  clear, 2 intended contacts, 0 collisions (screw 2.15 mm longer, knob top
  69.05 mm, frame 59.05 mm high).
- t2 run linked below.

## Regression impact and documentation

- Main body: shoes and knob sockets 2.9 mm lower (they follow the toy's face);
  the body has to be printed again to fit the real toy. Previews and STLs are
  regenerated with REQ-CHAT-20261126-007, which changes the same parts.
- Not printed or tested on the toy.

## Traceability

REQ-CHAT-20261126-006 -> SOT-MECH-005, SOT-MECH-007 -> WORK-000028 -> evidence (pending)

## Transitions

- 2026-11-27T02:00:49.527620+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-27T02:23:15.442795+00:00 active -> completed by agent-dev-20261123212513-b99e01
