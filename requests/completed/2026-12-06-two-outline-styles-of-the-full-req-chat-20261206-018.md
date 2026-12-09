# Request: Two outline styles of the full interface do not draw exactly the same line when 

**Request ID:** REQ-CHAT-20261206-018
**Source:** chat
**Type:** BUG
**Priority:** LOW
**Created:** 2026-12-06T23:52:33-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Two outline styles of the full interface do not draw exactly the same line when working memory is short, although docs/IMAGE_PROCESSING.md section 11 says the same marks and lines are drawn with somewhat longer joins. Found on the host under the device limits while checking SOT-IMG-004 (REQ-CHAT-20261206-015, WORK-000134, VER-000142, commit 191dbd4; evidence in evidence/VER-000142/). (1) An outline split into pieces loses its last piece when that piece is shorter than contour_min_length, because traceOutlines() applies the minimum length and the simplification per piece: in one measured case 4.9 of 758.5 pixels of line went missing (styles Outline, Sketch, Outline + shading). The existing case memory_long_outlines_are_split_and_lose_nothing only tests the one setting where nothing is lost. (2) Sketch draws a different wobble when a chain is split: roughenStrokes() seeds each stroke by its number, so one extra piece changes every stroke after it. Neither affects the three looks of the simple mode (Lines, Pattern, Crosshatch). Expected: a split outline is the same line as the unsplit one (minimum length and simplification decided for the whole chain, pieces joined exactly), and the wobble of a stroke does not depend on how many pieces came before it (seed from the strokes own geometry or from the chain). Tests at two working memories that compare the strokes. This is independent of the owners pending decision on SOT-IMG-004 (options A, B, C in WORK-000134): under B and C it is needed, under A it would be documented instead; do not start it before that decision.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: LOW
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: REFACTOR (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests REFACTOR: request statement is framed as refactor: simplification, split into)
  - evidence: 'does not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

- Intent (the agent's, 2026-12-08, after the owner's "SOT-IMG-004: C"): make an outline that is too long for one stroke the same line as with unlimited memory (minimum length and simplification decided for the whole chain, the pieces joined exactly) and Sketch's irregularity independent of the pieces, without holding a whole chain in memory under the device's limits and without changing anything at unlimited memory (the regression references stay byte for byte); say exactly what is guaranteed and what is not in the tests' names, `docs/IMAGE_PROCESSING.md` and the requirement. Host only; no board.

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
- Requirement: SOT-DRAW-001 in `docs/requirements/sketch_o_tron.md` (extended: an outline is the same line whatever the working memory); SOT-STO-003 (one test added to its list)
- Decision: none (no architecture change; the owner's choice of option C is recorded in REQ-CHAT-20261206-015)
- Work: WORK-000141
- Evidence: VER-000155 (PASS; test run 20261208T223610-3722915; host only, nothing ran on the board)
- Guaranteed: the strokes of an outline at any working memory, put end to end, are point for point the strokes of unlimited memory; Sketch draws the same line segments. Not guaranteed: the number of strokes a line comes in, and so the path the planner makes of an outline drawing; the time on the device (not measured)
