# WORK-000117: Process change: the repository constraint on motor hardware and the no-motor-gpio invariant's message follow V3 (proposed, for the owner's review)

**Test-Run:** 20261206T171446-2625350
**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-28-process-change-follow-up-of-re-req-auto-20261128-002.md
**Requirements:** SOT-PROD-003, SOT-ELEC-007, REQ-DEVOPS-023
**Decision:** ADR-000222
**Evidence:** VER-000128

## Scope

Process change: the repository constraint on motor hardware and the no-motor-gpio invariant's message follow V3.
Proposed in ADR-000222 for the owner's review; approved as written on 2026-12-06 and applied.

## Implementation

Step 1, prepared for the owner's review (`docs/process/process-protection.md`), nothing protected
changed:

- `docs/decisions/ADR-000222-motor-hardware-constraint-follows-v3.md` (then PROPOSED): why the
  constraint must change (V3, ADR-000209, implements an A4988 driver through the MCP23017; the
  AGENTS.md sentence "no driver chip ... assumed anywhere" is false for owner-approved code;
  ADR-000206 and ADR-000209 recorded the conflict), the exact new wording of the AGENTS.md bullet
  and of the `no-motor-gpio` message in `devsys.json` (pattern and files unchanged), the impact,
  and the steps after approval.
- `docs/decisions/decisions.txt`: the PROPOSED row.

Step 2, after the owner's approval. The approval is the request's follow-up of
2026-12-06T22:10:54Z: the owner chose "Approve as written" for exactly the AGENTS.md bullet and the
`no-motor-gpio` message in ADR-000222, nothing else in either file.

- `AGENTS.md` and `devsys.json` registered in the request's claim (`scripts/claim.py --own`) before
  they were edited.
- `AGENTS.md`, Repository Constraints: the bullet "Hardware only through `core/hal/hal.h`" replaced
  by the wording of ADR-000222, decision 1, word for word. No other line of the file is changed.
- `devsys.json`, invariant `no-motor-gpio`: the `message` replaced by the wording of ADR-000222,
  decision 2. `id`, `kind`, `files` and `pattern` are unchanged, and so is every other key of the
  file.
- `docs/decisions/ADR-000222-motor-hardware-constraint-follows-v3.md`: ACCEPTED, with the approval
  and the applied steps recorded under Process; `docs/decisions/decisions.txt`: the row ACCEPTED.

## Tests

- `python3 scripts/invariant_check.py --strict` after the two edits: `INVARIANTS: PASS (4 rule(s))`.
  The rule checks what it checked before (the CYD assigns no motor GPIO); only its message differs.
- `python3 scripts/run_tests.py --tier t2 --request <this request>`: run 20261206T171446-2625350,
  classification PASS, 5 jobs of 5 executed, none cached: devsys/structure, audits/drift,
  audits/doc_integrity, audits/invariants and scripts/unit (selected because `devsys.json` is one of
  its inputs). No product binary is affected, so none was built or run.

## Regression impact and documentation

- What changes: the hardware constraint agents read in `AGENTS.md`, and the message an agent sees
  when the `no-motor-gpio` rule fires. The pattern, the files checked, the code, the tests and the
  requirements do not change (SOT-PROD-003 and SOT-ELEC-007 already say this).
- Documentation: ADR-000222 and its manifest row are current. ADR-000206 and ADR-000209 keep their
  "Conflict recorded" sections as written at the time; ADR-000222 names both as what it resolves.
- No firmware, CAD or printed part is touched; the board was not used.

## Traceability

REQ-AUTO-20261128-002 -> SOT-PROD-003, SOT-ELEC-007, REQ-DEVOPS-023 -> ADR-000222 -> WORK-000117 -> evidence (see the Evidence header)

## Transitions

- 2026-12-06T17:07:42.160247+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T17:08:11.114273+00:00 active -> needs-review by agent-dev-20261205143522-fd5e1a: Process change prepared (ADR-000222, PROPOSED): AGENTS.md and devsys.json are protected and change only after the owner approves the wording in ADR-000222
- 2026-12-06T22:13:19.676283+00:00 needs-review -> active by agent-dev-20261206171247-a00da1: Owner approved ADR-000222's wording as written (follow-up 2026-12-06T22:10:54Z in the request file); applying exactly the two edits
- 2026-12-06T22:24:14.770281+00:00 active -> completed by agent-dev-20261206171247-a00da1
