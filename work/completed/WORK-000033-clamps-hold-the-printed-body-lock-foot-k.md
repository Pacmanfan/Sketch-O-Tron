# WORK-000033: Clamps hold the printed body (lock foot); knob gear socket reaches the knob; full CAD audit

**Test-Run:** 20261127T215705-460533
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-27-owner-2026-11-27-after-printin-req-chat-20261127-001.md
**Requirements:** SOT-MECH-001, SOT-MECH-003, SOT-MECH-005, SOT-MECH-006, SOT-MECH-007
**Evidence:** VER-000034

## Scope

The owner printed the main body (727cdae) and two clamps (464bdf8). The
clamps sat loosely in the body's lowered side rail and did not hold the body;
the knob gears did not reach the knobs. Redesign the clamps only (the body
stays as printed), fix the knob gears, audit every dimension and placement.

## Implementation

- Lock foot (`modules/clamp_system.scad`, `config.scad` lock_*): the 18 mm
  disc and captive left-hand thread of the pressure foot, plus an arm that
  lies in the existing notch of the body's side rail: the body can lift 0.5 mm
  at a clamp and slide 0.25 mm along the toy's side; the spine stops it
  outward. The arm turns inside the frame's spine, so the foot is screwed on
  inside the frame. Printed top face down (pad 0.3 below the contact face).
  Frames and screws reused. The pressure foot is removed.
- Knob gear socket (`config.scad` knob_floor_gap, `transmission.scad`,
  `motor_couplers.scad`): ends 2 mm above the toy's face whatever the knob
  height, open at the top; `gear_sleeve_d` lets the sleeve follow a measured
  bore without touching the body.
- Frozen printed parts: `frozen_parts.json`; `build.py check` and `parts`
  export main body, clamp frame and clamp screw and compare SHA-256 with the
  printed files (verified identical: 727cdae / 464bdf8).
- Checks: intended contacts that vanish fail (NO CONTACT); collision threshold
  0.5 -> 0.05 mm3; required hits for the body moved 0.2 mm beyond each clamp
  gap; frame tested where it stops against the ear (0.06 mm); thread overlap
  corrected (0.55, limit 0.5, stated); shadowed knob_d renamed; five
  hard-coded passes made information; lock-foot and socket checks
  (`lib/report.scad`, `lib/interference.scad`, `build.py`).
- Parts manifest `exports/parts_manifest.md` (volume, hash, printed status);
  stale STLs removed (CONCEPT_pressure_foot.stl).
- Views: `clamp_lock`, `clamp_lock_released` (section along the rail).
- Documentation: new `documentation/audit.md` (independent audit + hashes);
  `clamp_system.md`, `assembly.md` (installation contradicted the geometry),
  `print_guide.md`, `design_notes.md`, `dimensions.md` (measure knob_h,
  knob_d, printed bore before printing gears), `hardware_requirements.md`,
  `hardware/cad/README.md`, `docs/GALLERY.md`; requirements SOT-MECH-001,
  -006, -007 extended.

## Tests

- `python3 hardware/cad/build.py all`: 103 checks passed, 0 failed; 54 pairs
  clear, 3 intended contacts, 5 of 5 required hits, 0 failures; 3 of 3
  printed parts unchanged; all parts, views and drawings rendered.
- Hash comparison of earlier prints: pinion and cap unchanged since 04ffd5c,
  gear cover same shape, base plate 0.62 mm wider, knob gear changed.
- t2 run 20261127T215705-460533: PASS (structure, doc integrity, invariants, drift).

## Regression impact and documentation

- The main body, clamp frames and screws are byte-identical to the printed
  files. New prints: 2 knob gears, 2 lock feet. Nothing printed or tested yet;
  knob_h, knob_d and the printed bore are to be measured before the gears.

## Traceability

REQ-CHAT-20261127-001 -> SOT-MECH-001, SOT-MECH-003, SOT-MECH-005, SOT-MECH-006, SOT-MECH-007 -> WORK-000033 -> evidence (pending)

## Transitions

- 2026-11-28T02:37:56.149487+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-28T02:57:27.031191+00:00 active -> completed by agent-dev-20261123212513-b99e01
