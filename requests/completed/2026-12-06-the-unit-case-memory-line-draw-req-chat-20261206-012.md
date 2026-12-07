# Request: The unit case memory_line_drawings_go_through_an_access_point_cycle (tests/unit/

**Request ID:** REQ-CHAT-20261206-012
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-06T22:14:47-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The unit case memory_line_drawings_go_through_an_access_point_cycle (tests/unit/test_memory.cpp) gives a different result depending on where the source tree is: it passes in the repository's own directory (/home/dev/Sketch-O-Tron, all 257 unit cases pass there) and fails in an isolated copy of the same commit at a longer path. Recorded by three agents on 2026-12-06 and not investigated: WORK-000125 ('fails in the whole run (test_memory.cpp:1058) and passes alone' in an isolated tree of 88ac385; hypothesis only: the test's heap model counts the longer path of that tree), WORK-000124 / VER-000134 ('fails the same way in a pure copy of HEAD without this work's files at a path of the same length', tmp/req006-clean of 1f7d8ff; classified EXPECTED / PRE-EXISTING there), and the report of WORK-000129 (seen by another agent at a longer path). The coordinator has not reproduced it. Why it matters: AGENTS.md tells agents to use a per-request build tree or a worktree for the gate, and there this case fails for a reason that has nothing to do with their change; each has had to explain it away by hand. Expected: the case's result does not depend on the length of the tree's path or on which cases ran before it in the same process; if the model of the board's heap legitimately counts path strings, the paths it counts are the board's (fixed), not the host directory's. Find the cause (reproduce at two path lengths, whole run and alone), say whether the board's own behaviour is affected at all (the board's paths are fixed), fix the test or the model, and add a check that would catch a path-length dependence. Not a firmware change unless the cause is in core/.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUILD (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests BUILD: build/compile/link failure in the request statement)
  - evidence: 'fails' [head]; 'fails' [head]; 'fails' [head]; 'fixed' [head]; 'fix' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

- Intent (the agent's, 2026-12-06): reproduce the case's failure from one commit at several tree path lengths, whole run and alone, Debug and Release; find what makes the result differ (the host directory in the model's heap, state left by earlier cases, or both) and show it with the model's own figures; say whether the board can be affected; make the model's heap independent of the tree's place and of the cases run before, at the place the dependence comes from, without changing what the case checks; add a check that fails when either dependence comes back; look at the other cases on the same model. Tests and their support code only unless the cause is in `core/`. The board is not touched.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (Inferred Intent)
- Requirement: SOT-STO-003 in `docs/requirements/sketch_o_tron.md` (extended: what the heap model is asked for is the board's, never the host's)
- Decision: none (no architecture change)
- Work: WORK-000132
- Evidence: VER-000141 (test runs 20261206T231636-409216, 20261206T233015-822257)
- Open: two host-budget cases outside the model still have the tree's path in single figures (not changed); the import case's lowest free heap differs between Debug and Release (not looked into). Nothing was run on the board, and nothing here needs it.
