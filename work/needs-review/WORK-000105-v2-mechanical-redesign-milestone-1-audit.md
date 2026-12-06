# WORK-000105: V2 mechanical redesign, milestone 1: audit of the V1 prototype, measurements required, motor and gear calculations, V2 reference skeleton

**Status:** needs-review
**Type:** feature
**Request:** requests/processing/2026-12-05-sketch-o-tron-v2-complete-mech-req-chat-20261205-023.md
**Requirements:** SOT-MECH-011, SOT-MECH-005, SOT-MECH-006
**Evidence:** VER-000110
**Test-Suites:** sot_cad_v2

## Scope

V2 mechanical redesign, milestone 1: audit of the V1 prototype, measurements required, motor and gear calculations, V2 reference skeleton

## Implementation

V1 (`hardware/cad/`) is not changed: no file under it is modified, and no printed part's STL
changes (`build.py check` PASS, frozen parts 3 of 3 unchanged). No V2 file is printable.

- `docs/PHYSICAL_DESIGN_SPEC_V2.md`: the owner's V2 brief, verbatim.
- `docs/requirements/sketch_o_tron_mechanical.md`: SOT-MECH-011 (a separate revision, audit
  first, no geometry from unmeasured values, motors chosen after the torques are measured;
  adopting V2 supersedes SOT-MECH-002, -004 and -007). `docs/requirements/requirements.txt`
  row `sketch-o-tron-mech-v2`; that row went into origin in ecdab20 (another agent's commit
  swept in the shared manifest).
- `hardware/cad_v2/documentation/audit_v1_baseline.md`: **Milestone 1, the audit** (brief
  section 2). It covers:
  - the inventory and the layout with its height stack;
  - the gears: 39:49 herringbone, ratio 1.256, centre distance 44;
  - every interface: clamp, motors, gears, knob socket, CYD, MCP23017, power, kickstand;
  - the known problems;
  - 14 discrepancies (D1-D14) between the CAD, the documents, the firmware and the
    prototype;
  - what works, and 13 problems for V2 (P1-P13).
- `hardware/cad_v2/documentation/measurements_required.md`: 49 measurements in groups A-H
  (toy, knob torques, motors and drivers, prototype against CAD, CYD and cables, power parts,
  kickstand, printer), each with the method, the tool, the current value's status and what it
  decides; plus the physical tests that come later.
- `hardware/cad_v2/documentation/motor_comparison.md`: the owned motor against 8 NEMA 14
  candidates and 4 short NEMA 17 brackets, from published datasheets (D/L marked); the fit
  with the A4988 at 12 V; the decision rule. Nothing is selected.
- `hardware/cad_v2/documentation/layout_options.md`: the start of Milestones 2 and 4.
  - Motor topologies A-D, the ratio against step rate, the fascia heights.
  - Three ways to put the USB on the left, the side connectors, the collar and the kickstand.
  - For each decision, the measurement it waits for.
- `hardware/cad_v2/config_v2.scad`: tagged parameters [V]/[R]/[P]/[D]/[F]/[C].
  - `= V1 name` mirrors: 61, compared with V1's config.
  - [F] values: 6, compared with `core/`.
  - The NEMA 14 values come from datasheets.
- `hardware/cad_v2/main_v2.scad`, `lib/reference_v2.scad`: reference geometry only.
  - The toy, the knobs, the placeholder window, the clamping band.
  - The motor envelopes, the gear outlines, the knob-gear limit, and the CYD with its USB and
    SD edges.
  - Views: `reference`, `motor_options`, `cyd_sides`.
- `hardware/cad_v2/lib/report_v2.scad`: the calculations behind the generated
  `documentation/gear_calculations.md`. Six sections:
  1. baseline;
  2. speeds and step rates;
  3. ratio limits per motor;
  4. effects of a higher ratio;
  5. heights;
  6. room for the side connectors.
- `hardware/cad_v2/build_v2.py`: `check` runs the tags, the V1 mirrors, the firmware values,
  the renders, a no-printables check, the calculations and V1's frozen-part comparison
  (through V1's build.py, read only). `views` makes the previews. Scratch files go to `tmp/`.
- `hardware/cad_v2/README.md`, `exports/previews/v2_*.png`.
- `scripts/test_manifest.json`: suite `sot_cad_v2` (t1).
- `docs/README.md`: an entry for the V2 brief and `hardware/cad_v2/`.

## Tests

- New suite `sot_cad_v2` (`python3 hardware/cad_v2/build_v2.py check`, t1). It covers:
  - the tags;
  - the 61 V1 mirrors and the 6 firmware values;
  - 3 reference renders;
  - no printable file;
  - 43 calculation rows with no failure;
  - the V1 frozen parts, 3 of 3.
- `python3 hardware/cad/build.py check` run by hand: PASS, 121 checks, frozen 3 of 3 (V1 has
  no registered suite).
- No physical test and no printed fit test: V2 has no part.
- `python3 scripts/run_tests.py --tier t2 --request <request>`: PASS (run below).
  - The first run, 20261205T233312-2922486, is classified **BLOCKED / ENVIRONMENTAL**:
    - its `sot_cad_v2` failed because the OpenSCAD development AppImage moved during the run,
      from `~/Desktop` to `~/Applications` (AppImageLauncher);
    - the stable build left on the Desktop exports different STL bytes, so V1's frozen-part
      hashes read CHANGED with no file changed (audit D14);
    - `build_v2.py` now finds the development build in either place, and the rerun passed.
  - V1's own `build.py` is not changed: it needs `OPENSCAD=` set until the AppImage is back on
    the Desktop.

**Test-Run:** 20261205T234104-2975910

## Regression impact and documentation

- No firmware, core, UI or V1 CAD file changes, so there is no effect on the device or the
  printed parts.
- `build_v2.py check` reads `core/hal/mcp23017.h`, `core/configuration/settings.h` and
  `core/motion/mcp_stepper.h`. A change of the step division, the steps per unit, the speeds,
  the acceleration or the step-rate limit there makes it fail until `config_v2.scad` follows.
  That is intended: the calculations would be stale otherwise.
- Documentation: `docs/README.md`, `hardware/cad_v2/README.md`, SOT-MECH-011 and the
  documents above.
- V1 documentation is stale in places (audit D4-D7). It is listed, not corrected here: that
  is a separate change to V1's documents.

## Traceability

REQ-CHAT-20261205-023 -> SOT-MECH-011, SOT-MECH-005, SOT-MECH-006 -> WORK-000105 -> VER-000110

## Transitions

- 2026-12-06T04:11:50.795442+00:00 created in active by agent-dev-20261205230530-32ad18
- 2026-12-06T04:42:03.094193+00:00 active -> needs-review by agent-dev-20261205230530-32ad18: V2 Milestone 1 (the audit), the measurement list, the gear and motor calculations and the V2 reference skeleton are done. Milestones 2-7 (layout, collar, motors and gears, enclosure, kickstand, printable parts) need the owner's measurements and decisions (hardware/cad_v2/documentation/measurements_required.md). Measurements: (1) the drawing-window boundary from the front and side edges, M-A5; (2) the toy's width, depth, thickness at 6 points, side profile, face map and back, M-A1..A4, A9, A10; (3) the knob position, diameter, height and play, M-A6..A8; (4) the knob torques per knob and direction (breakaway, running, near the edges, after a reversal), the dead zone and the travel per knob turn, M-B1..B6; (5) the motor label, coil resistance, A4988 VREF and sense resistor, and the hole pattern, M-C1..C5; (6) which printed parts are fitted, the case stand-off on the face, the gear backlash, M-D1, D2, D4; (7) the CYD USB connector, the USB cable plug and bend, the microSD protrusion, M-E1..E3; (8) the switch and jack nuts and the adapter plug, M-F1, F2; (9) the display angle, the mass and the centre of gravity, M-G1, G2; (10) the printer bed size, material and shrinkage, M-H1. Decisions: which way the USB reaches the left side (layout_options.md section 4: turn the board, a panel-mount extension, or a channel); adopting V2 supersedes SOT-MECH-002, -004 and -007.

## Escalation 2026-12-05

Reason: the remaining V2 milestones need the owner's measurements and decisions. Nothing
blocks V1, which stays the current design.

Evidence:

- `hardware/cad_v2/documentation/measurements_required.md` (49 items, A-H, each with method
  and tool);
- `audit_v1_baseline.md` section 7 (which problem waits for which measurement);
- `layout_options.md` ("waits for M-...").

First to measure:

1. M-A5, the drawing-window boundary;
2. M-B1..B4, the knob torques;
3. M-C1/C4, the motor label and VREF;
4. M-A1..A4, A6, A7, the toy and knob dimensions;
5. M-D2/D4, the case stand-off and backlash;
6. M-E1/E2, the USB connector and plug;
7. M-F1/F2, the switch and jack nuts and the adapter plug;
8. M-G1/G2, the display angle, mass and centre of gravity;
9. M-H1, the printer and material.

Owner decisions:

- (A) the USB on the left by turning the CYD 180 degrees (SD to the rear, firmware rotation
  90); (B) by a panel-mount extension (recommended by the brief's wording); or (C) by a cable
  channel;
- whether to adopt V2 at all, which supersedes SOT-MECH-002, -004 and -007.

Resume: `python3 scripts/claim.py --claim-request <file>`, then
`python3 scripts/work.py transition WORK-000105 --to active` once the measurements are in
`config_v2.scad`.
