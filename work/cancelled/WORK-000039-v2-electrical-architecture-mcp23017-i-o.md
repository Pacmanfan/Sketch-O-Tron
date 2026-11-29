# WORK-000039: V2 electrical architecture: MCP23017 I/O hub, no CYD LED/speaker taps, motion controller proposal

**Test-Run:** 20261129T110735-51375
**Status:** cancelled
**Type:** feature
**Request:** requests/processing/2026-11-29-owner-2026-11-29-sketch-o-tron-req-chat-20261129-001.md
**Requirements:** SOT-ELEC-001, SOT-ELEC-008, SOT-ELEC-009, SOT-ELEC-010, SOT-ELEC-011, SOT-ELEC-012
**Decision:** ADR-000208
**Evidence:** VER-000041
**Test-Suites:** sot_electrical, sot_electrical_v2

## Scope

The owner's V2 prompt (`docs/ELECTRICAL_V2_SPEC.md`): an MCP23017-centred
electrical architecture with no CYD LED/speaker taps. It covers an audit of the
board and firmware first, a V2 source set beside a preserved V1, deterministic
STEP/DIR, and a motion controller evaluated as a separate proposal if direct
pins are not practical. Documentation and hardware design only: no firmware,
core or UI change (scope boundary of the prompt, section 13).

## Implementation

- `docs/ELECTRICAL_V2_SPEC.md`: the owner's prompt, verbatim.
- `hardware/electrical/wirelib.py` (new): the drawing primitives, wire list,
  connectivity proof, pin index, board.h reader, tables and PNG rendering,
  moved out of V1's `wiring.py` and parameterised by each revision's data.
- `hardware/electrical/wiring.py` (V1): now imports the engine. Its data,
  drawing and generated files are unchanged (byte-identical outputs).
- `hardware/electrical/v2/wiring.py` (new), the V2 source:
  - components, nets, unconnected pins, wire list;
  - the audit of every CYD GPIO;
  - the MCP23017 table (16 pins: direction, active level, pull, reset
    state, firmware function, fitted or reserved);
  - the motion-controller (A6, Raspberry Pi Pico, proposed) table;
  - the rules (connectors only, no LED/speaker/strap/flash/serial pins,
    audit against board.h, no spare output pin left, STEP/DIR only from A6,
    per-driver ENABLE pull-ups, GPA7/GPB7 outputs only, C3 at the expander,
    one 3.3 V source, A6 supply through D2, I2C addresses, no 12/5 V on
    logic, firmware defines no motor pin, V1 still valid);
  - the generated-file currency check;
  - a 10-case mutation self-test;
  - the schematic, layout, `connections.md` and `pin_allocation.md`.
- `hardware/electrical/v2/README.md` (new): the architecture, the audit
  findings (including V1 defects), the STEP/DIR options compared, the MCP23017
  implementation and start sequence, firmware implications (proposal), power
  verification, physical wiring instructions, the V2 power-up checklist and
  open questions.
- Generated: `v2/wiring_diagram.svg/.png`, `v2/layout.svg/.png`,
  `v2/connections.md`, `v2/pin_allocation.md`.
- ADR-000208 (PROPOSED: the owner approves A6), SOT-ELEC-008..012,
  SOT-ELEC-001 scope; manifest lines.
- `scripts/test_manifest.json`: suite `sot_electrical_v2`.
- Follow-up note appended to REQ-AUTO-20261128-001 (its V1 STEP/DIR target
  is withdrawn; the V2 target applies only if A6 is approved).

## Tests

- New suite `sot_electrical_v2` (`python3 hardware/electrical/v2/wiring.py check`):
  rules, generated files current (6 of 6), V1 check, self-test (10 of 10
  broken designs rejected, each for the intended reason). A stale generated
  file was shown to fail it.
- `sot_electrical` (V1) still passes; V1 outputs were compared byte for byte
  before and after the engine move.
- t2 run 20261129T110735-51375: everything passes except scripts/unit, which
  has the two pre-existing failures caused by the git-ignored `auto_ci_cd/`
  (EXPECTED / PRE-EXISTING, VER-000041).

## Regression impact and documentation

- V1 files: unchanged output. Its README gains a banner: kept for comparison,
  do not build, its procedures still apply.
- Updated: `README.md`, `docs/README.md`, `docs/CYD_CONFIGURATION.md`,
  `docs/KNOWN_LIMITATIONS.md`.
- No firmware, core, UI, simulator or CAD change; no printed part
  invalidated.
- Outstanding (owner):
  - approve the motion controller A6 (or choose the ESP32-C3 alternative);
  - the pending A/B decision on `auto_ci_cd/`, which decides the scripts/unit
    failures.

## Traceability

REQ-CHAT-20261129-001 -> SOT-ELEC-001, SOT-ELEC-008, SOT-ELEC-009, SOT-ELEC-010, SOT-ELEC-011, SOT-ELEC-012 -> ADR-000208 -> WORK-000039 -> VER-000041

## Transitions

- 2026-11-29T16:05:59.787097+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-29T16:13:50.406113+00:00 active -> needs-review by agent-dev-20261123212513-b99e01: V2 documentation complete and its checks pass (sot_electrical_v2, sot_electrical, audits). Two owner decisions remain: (1) approve the proposed motion controller A6 (Raspberry Pi Pico) on which V2's STEP/DIR depend; (2) the pending A/B decision on the git-ignored auto_ci_cd/ directory whose files cause the two pre-existing scripts/unit failures that keep the gate at FAIL (waive, or move it out of the repository).
- 2026-11-29T16:22:44.528073+00:00 needs-review -> cancelled by agent-dev-20261123212513-b99e01: Superseded by the owner (chat, 2026-11-29): the V3 prompt (REQ-CHAT-20261129-002) routes STEP/DIR through the MCP23017 instead of V2's proposed motion controller. The V2 documentation stays in hardware/electrical/v2/ as history (ADR-000208 superseded by the V3 ADR).
