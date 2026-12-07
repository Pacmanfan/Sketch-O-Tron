# WORK-000035: Sketch-O-Tron V1 electrical wiring reference: schematic, connection tables, wire list, layout, power-up checklist

**Test-Run:** 20261128T214426-1850025
**Status:** cancelled
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-owner-2026-11-28-add-as-a-tick-req-chat-20261128-002.md
**Requirements:** SOT-ELEC-001, SOT-ELEC-002, SOT-ELEC-003, SOT-ELEC-004, SOT-ELEC-005, SOT-ELEC-006, SOT-ELEC-007, SOT-PROD-003, SOT-MECH-004
**Decision:** ADR-000206
**Evidence:** VER-000036
**Test-Suites:** sot_electrical

## Scope

The owner's specification `docs/ELECTRICAL_WIRING_SPEC.md` (kept verbatim):

* a build-ready wiring reference for the selected electronics: CYD, two
  A4988 drivers with bipolar steppers, an MCP23017, an LM2596, a 12 V jack,
  switch and supply;
* deliverables A–G: the schematic; the GPIO, A4988, MCP23017 and power
  tables; the physical layout; the power-up checklist;
* GPIOs validated against the board and the firmware, nothing invented,
  unknowns flagged provisional.

This request covers documentation and a check only. The firmware drives none
of these pins. That work is the follow-up REQ-AUTO-20261128-001.

## Implementation

- `hardware/electrical/wiring.py` (new, standard library only) is the single
  source. It holds:
  - every component with its pins, nets, the pins left free (with the
    reason) and the physical wire landings (`LANDING`, `OWN_WIRES`, the
    on-board link `INTERNAL`);
  - the GPIO plan, and the board and datasheet facts used by the rules.

  `check` validates it; `build` generates:
  - `wiring_diagram.svg/.png`: reference designators, pin names, colour
    classes, junction dots, automatic hop arcs at crossings, legend, and a
    ground/3.3 V landing inset;
  - `connections.md`: tables B–E, the wire list (63 rows), every
    component;
  - `layout.svg/.png`: a plan view drawn from the CAD's centre-section
    dimensions.
- `hardware/electrical/README.md` (new) holds:
  - the power architecture;
  - the A4988 connections, the current-limit procedure
    (`VREF = 8·I·RCS`, R050/R068/R100) and coil identification;
  - the MCP23017;
  - the LM2596 adjustment;
  - fuse, polarity, ground star, gauges and separation;
  - the layout notes and the 11-step power-up checklist (G);
  - the firmware prerequisites, the verify-before-power list and sources.
- Design (ADR-000206):
  - STEP/DIR on four soldered taps (IO4, IO16, IO17 at the RGB LED; IO26 at
    the speaker input);
  - I2C on P3 (IO21 SDA, provisional; IO22 SCL), the expander's INTA on
    IO35;
  - the MCP23017 at 0x20 on 3.3 V drives the shared ENABLE (GPA0, 10 k
    pull-up holds the drivers off) and MS1–MS3 (GPA1–3); GPB0–3 reserved;
  - 3.3 V logic;
  - 12 V jack, T2A, switch, TB1 to both VMOT pins (100 µF at each module)
    and the LM2596 (5.0 V), then 1N5819 into P1 VIN; star ground at TB2.
- Faults found and fixed while building it:
  - the first generated wire list sent C1/C2 to the terminal blocks
    instead of across each driver's own VMOT/GND pins;
  - the ground inset disagreed with the wire list.

  The wire list is now explicit data. `check` proves that each net's wires
  join all of its pins and that each capacitor sits at its driver. A
  mutation test confirmed that seven kinds of deliberate faults are caught.
- Requirements:
  - `docs/requirements/sketch_o_tron_electrical.md` (new, SOT-ELEC-001..007);
  - SOT-PROD-003 (amended: the firmware assigns nothing until a driver
    request);
  - SOT-MECH-004 (amended: the electronics are selected);
  - a manifest line.
- Decision: ADR-000206 with a manifest line. It records the conflict with
  the `AGENTS.md` wording, which goes to the PROCESS-CHANGE request
  REQ-AUTO-20261128-002.
- Firmware finding: `board.h` drives IO21 as a second backlight on the
  resistive board, so P3-1 must not be connected until
  REQ-AUTO-20261128-001 frees it.

## Tests

- New suite `sot_electrical` (`scripts/test_manifest.json`, tier t1):
  `python3 hardware/electrical/wiring.py check`. It checks that:
  - every pin is accounted for and every net is joined by the wire list;
  - the GPIOs are against `board.h` and the ESP32 rules (flash, strapping,
    UART0, input-only, backlight);
  - STEP/DIR do not come from the expander;
  - the A4988 VMOT/VDD/logic thresholds, the RESET–SLEEP tie, the bulk
    capacitor's value and placement, and the ENABLE pull-up and driver are
    correct;
  - the MCP23017 supply, bus voltage, address and RESET bias are correct;
  - no 12 V reaches a logic part.

## Regression impact and documentation

- No code, firmware, CAD or printed part changes; no product test is
  affected.
- Documentation updated:
  - `docs/CYD_CONFIGURATION.md`
  - `docs/HARDWARE_ABSTRACTION.md`
  - `docs/KNOWN_LIMITATIONS.md`
  - `docs/README.md`
  - `README.md`
  - `hardware/cad/documentation/assembly.md` (wiring routes)
- Printed parts invalidated by this change: none.

## Escalation 2026-11-28

Reason: the completion gate (`evidence/gates/WORK-000035.json`) fails only on
the linked t2 run 20261128T214426-1850025.

* In it, `scripts/unit` has two failures:
  * `test_workers.Identity.test_no_machine_specific_paths`
  * `test_no_vendor_identity_outside_the_documented_exception`
* Both scan the untracked, git-ignored `auto_ci_cd/` checkout inside the
  repository. Every hit is under `auto_ci_cd/.agent/state/runtime/`.
* VER-000002 recorded the same two failures on 2026-11-24, and they keep
  REQ-CHAT-20261124-001 in needs-review.
* The suite reports exit status only, so `scripts/test_quarantine.json`
  cannot match the cases.
* All 13 other gate checks pass. The new suite `sot_electrical` and t0
  pass.

Evidence: VER-000036; `build/debug/test-results/runs/20261128T214426-1850025/001-scripts_unit.log`.

Options:

* (A) The owner completes with `--waive-gate "<reason>"` (recorded).
* (B) The owner moves `auto_ci_cd/` out of the repository (it is not part of
  the project; `.gitignore` excludes it). Then t2 is re-run and the request
  completes through the gate. This also unblocks REQ-CHAT-20261124-001.
* (C) A follow-up makes `test_workers.Identity` skip git-ignored paths. This
  is a change to a verification test, so it needs a process-change request.

Recommended: (B).

## Escalation 2026-12-06

Reason: the owner decides whether this ticket is completed or rejected. A new test run alone
does not settle it.

What changed since the escalation of 2026-11-28:

* Its options (A), (B) and (C) are no longer the question. The two `scripts/unit` cases pass
  since 2026-12-03 (ADR-000211: the identity checks skip `auto_ci_cd/`). On 2026-12-06 the
  owner was asked whether this ticket may be closed with a gate waiver and did not choose it
  (recorded in REQ-CHAT-20261128-004).
* The gate's rule changed on 2026-12-06 (ADR-000226, REQ-DEVOPS-019). The linked failed run
  20261128T214426-1850025 no longer fails the gate once a later run supersedes it. For this
  ticket that takes: the request claimed, `scripts/test_manifest.json` registered again (the
  one code file of the failed run), `scripts/run_tests.py --tier t2 --request <file> --no-cache`
  with the six groups of the failed run (the four t0 groups, `scripts/unit` and
  `sot_electrical/wiring`), and that run linked in a new evidence record. Read on 2026-12-06:
  `python3 hardware/electrical/wiring.py check` reports no error, and `scripts/unit` passed in
  two other requests' runs that day. The run for this ticket was not made: see below.

What a run does not settle:

* The specification's final acceptance criteria (`docs/ELECTRICAL_WIRING_SPEC.md`) include "The
  CYD GPIO assignments are validated". Five of the seven assignments are provisional (IO21,
  IO4, IO16, IO17, IO26), to be checked on the parts before power
  (`hardware/electrical/README.md` section 9). V1 was never built or powered (VER-000036).
* On 2026-11-29 the owner rejected V1's four soldered taps. V3 is the current design
  (ADR-000209), and `hardware/electrical/README.md` says "Do not build from V1". The checks of
  section 9 will therefore not be made on V1.

Evidence: VER-000036; `hardware/electrical/README.md` (banner, status line, section 9);
`hardware/electrical/connections.md` (table B); ADR-000209.

Options:

* (A) The owner accepts V1 as the reference document that was delivered, provisional pins
  included. An agent then makes the run described above and completes the ticket through the
  gate. No waiver is involved.
* (B) The owner rejects the ticket as superseded by V3
  (`scripts/claim.py --reject-request <file> --reason ...`). The files stay in the repository
  as the record of V1.
* (C) It stays parked.

## Traceability

REQ-CHAT-20261128-002 -> SOT-ELEC-001, SOT-ELEC-002, SOT-ELEC-003, SOT-ELEC-004, SOT-ELEC-005, SOT-ELEC-006, SOT-ELEC-007, SOT-PROD-003, SOT-MECH-004 -> WORK-000035 -> evidence (pending)

## Transitions

- 2026-11-29T02:43:52.170481+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-29T02:50:26.723037+00:00 active -> needs-review by agent-dev-20261123212513-b99e01: Completion gate fails only on the linked t2 run: scripts/unit has 2 EXPECTED / PRE-EXISTING, ENVIRONMENTAL failures (test_workers.Identity scans the untracked, git-ignored auto_ci_cd/ checkout; same as VER-000002). Every other gate check passes. Human decision needed: waive the gate (--waive-gate) or move auto_ci_cd/ out of the repository so t2 can pass.
- 2026-12-07T16:13:07.572014+00:00 needs-review -> cancelled by agent-dev-20261207111307-6ab95f: Owner, 2026-12-07: the V1 wiring document is superseded by V3 ("superceded by v3"). V1 was never built or powered (VER-000036); hardware/electrical/README.md already says "Do not build from V1" and points to hardware/electrical/v3/ (ADR-000209). The delivered V1 files stay in the repository as a labelled historical record; nothing further is to be done on this work.
