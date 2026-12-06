# WORK-000117: Process change: the repository constraint on motor hardware and the no-motor-gpio invariant's message follow V3 (proposed, for the owner's review)

**Status:** needs-review
**Type:** process-change
**Request:** requests/processing/2026-11-28-process-change-follow-up-of-re-req-auto-20261128-002.md
**Requirements:** SOT-PROD-003, SOT-ELEC-007, REQ-DEVOPS-023
**Decision:** ADR-000222
**Evidence:** pending

## Scope

Process change: the repository constraint on motor hardware and the no-motor-gpio invariant's message follow V3 (proposed, for the owner's review)

## Implementation

Prepared for the owner's review, as `docs/process/process-protection.md` requires; nothing protected
is changed yet.

- `docs/decisions/ADR-000222-motor-hardware-constraint-follows-v3.md` (PROPOSED): why the
  constraint must change (V3, ADR-000209, implements an A4988 driver through the MCP23017; the
  AGENTS.md sentence "no driver chip ... assumed anywhere" is false for owner-approved code;
  ADR-000206 and ADR-000209 recorded the conflict), the exact new wording of the AGENTS.md bullet
  and of the `no-motor-gpio` message in `devsys.json` (pattern and files unchanged), the impact,
  and the steps after approval.
- `docs/decisions/decisions.txt`: the PROPOSED row.
- `AGENTS.md` and `devsys.json` are not registered or edited: that waits for the owner's approval.

## Tests

- None yet: no protected artifact or code is changed. `scripts/invariant_check.py --strict` passes
  on the current tree (4 rules; the CYD assigns no motor GPIO), which the proposed message keeps.
  After approval: the two edits, `invariant_check.py --strict` and the t2 tier, then the gate.

## Regression impact and documentation

- After approval: what agents read as the hardware constraint, and the invariant's message. The
  pattern, the files checked, the code, the tests and the requirements do not change
  (SOT-PROD-003 and SOT-ELEC-007 already say this).

## Traceability

REQ-AUTO-20261128-002 -> SOT-PROD-003, SOT-ELEC-007, REQ-DEVOPS-023 -> ADR-000222 -> WORK-000117 -> evidence (pending, after the owner's review)

## Transitions

- 2026-12-06T17:07:42.160247+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T17:08:11.114273+00:00 active -> needs-review by agent-dev-20261205143522-fd5e1a: Process change prepared (ADR-000222, PROPOSED): AGENTS.md and devsys.json are protected and change only after the owner approves the wording in ADR-000222
