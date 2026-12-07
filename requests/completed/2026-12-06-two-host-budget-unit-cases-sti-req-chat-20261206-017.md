# Request: Two host-budget unit cases still carry the length of the source tree path in the

**Request ID:** REQ-CHAT-20261206-017
**Source:** chat
**Type:** BUG
**Priority:** LOW
**Created:** 2026-12-06T23:52:33-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Two host-budget unit cases still carry the length of the source tree path in their figures, the same host artefact REQ-CHAT-20261206-012 removed from the heap model cases (WORK-000132, f83d3fe; reported there as left open). (1) line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image enforces a real heap cap with 136 bytes to spare at Tier 5 (7,032 of 7,168); individual pictures peaks grow about 1 to 2 bytes per character of tree path (photo_detail at Tier 5: 5,624 B at a 23-character tree, 5,720 B at 103). The worst peak did not move across four trees, and the case passed at scratch roots of 5 to 200 characters, but at what path length it would fail was not measured. (2) storage_a_stored_picture_is_read_into_a_canvas_a_row_at_a_time: 152 B against 232 B of 8,192 allowed. A failure of (1) in an agents isolated tree would look like a product memory regression while being a host artefact. Suggested by the agent that found it: move ModelDir (relative roots of the boards mount-point lengths) from tests/unit/test_memory.cpp into tests/support/fixtures.* and use it in both cases; this shifts a few figures recorded in docs/PERFORMANCE.md by tens of bytes, which must then be re-recorded and said so. Tests only; no firmware change.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: LOW
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: failure
  - evidence: 'failure' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

- Intent (the agent's, 2026-12-07): take the scratch directory's path (the source tree's path and the process id) out of what the two cases count, at the place it comes from (the root of the store the case makes), the way REQ-CHAT-20261206-012 did for the heap model cases; the budget each case holds its figure against stays what it is (the tier's need, 8,192 bytes) and no limit is raised. Measure before and after from one commit in trees at two path lengths, whole binary and the cases alone, and find the path length at which the first case fails today. Add a check that fails when the directory, or something made on first use, comes back into the count. Re-record the figures the documents hold and say so. Tests and their support code only; nothing under `core/`, `ui/` or `firmware/`; the board is not touched.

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
- Requirement: SOT-STO-003 in `docs/requirements/sketch_o_tron.md` (extended: the same rule for a case that counts the host's heap around a store without the model)
- Decision: none (no architecture change)
- Work: WORK-000135
- Evidence: VER-000145 (test runs 20261207T010552-1261898, 20261207T011242-1287898)
- Open: nothing of the request. Looked at and not changed: `line_route_memory_stays_within_the_tier` has the same kind of store and prints the same figures at scratch directory paths of 1 to 600 characters (it moves at 800 and fails at 1,500); `ModelDir` of `tests/unit/test_memory.cpp` duplicates the new `BoardDir` until that file, registered to REQ-CHAT-20261206-014, is free. Nothing was run on the board, and nothing here needs it.
