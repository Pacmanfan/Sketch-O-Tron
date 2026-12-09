# Request: Requirement SOT-IMG-004 says 'Identical image and settings always give identical

**Request ID:** REQ-CHAT-20261206-015
**Source:** chat
**Type:** DOCUMENTATION
**Priority:** LOW
**Created:** 2026-12-06T22:56:21-05:00
**Status:** needs-review
**Attachments:** - none

## Original User Statement

> Requirement SOT-IMG-004 says 'Identical image and settings always give identical results' with no exception, but the plan stage sizes its work from the memory that is free when it starts (limits.workMemory in core/application/app.cpp; orderBatch, inkCellFor, wayCells, tileCap in core/application/pipeline.cpp and core/drawing/planner.cpp), so the order of strokes and the joins of a Crosshatch drawing differ slightly with free memory: on the board, movements -5% to +4% and length -1% to +3% between two firmware images with the same strokes (docs/audits/memory-pipeline-audit.md 16.10); on the host 49 of 72 algorithm and style combinations give a different number of path points at working memories of 20,000, 32,000 and 48,000 bytes. docs/IMAGE_PROCESSING.md and docs/KNOWN_LIMITATIONS.md already describe this; the requirement does not. The coordinator put the choice to the owner on 2026-12-06 as 'Either the requirement gets an exception or the planner gets fixed batch sizes' and the owner answered 'ok' without naming one. The coordinator reads that as agreement to the smaller change, the exception in the requirement, and told the owner so; if the owner says otherwise, this request changes. Wanted: SOT-IMG-004 states precisely what is guaranteed (the same image, settings and working memory give the same result; the strokes drawn do not depend on memory, only their order and the joins may, within the limits the documents give; Pattern and the other raster looks are identical regardless) and what is not, traces to the tests that fix the working memory, and the documents agree with it. No code change.

## Classification

- Type: DOCUMENTATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: LOW
- Source: chat
- classification:
  - proposed_type: DOCUMENTATION (override)
  - final_type: DOCUMENTATION
  - heuristic_type: DOCUMENTATION (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as documentation: docs, documents
  - evidence: 'docs' [head]; 'docs' [head]; 'docs' [head]; 'documents' [head]; 'documents' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate documentation per classification; derive requirement and verify.

- Intent (the agent's, 2026-12-06): check, against the committed code and the existing tests, what of a conversion's result depends on the working memory and what does not, look by look and style by style; then word SOT-IMG-004 and bring `docs/IMAGE_PROCESSING.md` and `docs/KNOWN_LIMITATIONS.md` into agreement with it. Documents only; no code and no test is changed. The coordinator's condition: where the code contradicts what the documents already promise, stop and report, and do not word around it.
- Intent (the agent's, 2026-12-08, after the owner's "SOT-IMG-004: C"): word SOT-IMG-004 as the code is after REQ-CHAT-20261206-018 (each claim of `evidence/VER-000142/proposed-wording.txt` checked again against the code as it is now, the scratch runs repeated on it): what is the same for the same working memory, what never follows the working memory, what follows it with a note, and what follows it without a note and without a bound, with the Crosshatch figures the owner was shown; state how it stands to SOT-DRAW-002 without rewording SOT-DRAW-002; bring `docs/IMAGE_PROCESSING.md` and `docs/KNOWN_LIMITATIONS.md` to it and correct "ordered in batches"; add fast tests for what the requirement promises and no test asserted. The original statement's "No code change" holds for `core/`; tests are added on the coordinator's instruction. Host only; no board.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-09T02:59:06.123358+00:00

> OWNER DECISION 2026-12-08 (chat, verbatim: "SOT-IMG-004: C"), answering WORK-000134's escalation of 2026-12-06 (options A, B, C). So: option (A) for the requirement, the exception worded as the code is (evidence/VER-000142/proposed-wording.txt as the starting point; the documents brought to it; D corrected), and the two defects A (an outline in pieces: minimum length and simplification by the piece, not the chain) and B (Sketch's irregularity seeded by the stroke's number) fixed with tests under a request of their own. What the coordinator showed the owner before the choice: Pattern is always identical; Crosshatch draws the same hatching lines but with little memory its joins cross 2 to 7 times more blank paper (photo_detail: 120 units at unlimited and 96,000 bytes, 241 at 48,000, 343 at 24,576, 809 at 12,000); Lines draws less detail with a note; under C "Crosshatch's extra joins at low memory remain"; B (the same drawing at any memory, more refusals) can follow as its own ticket if the joins bother the owner on real drawings. REQ-CHAT-20261206-018 waited for this choice.


## Follow-up Context


## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (Inferred Intent, 2026-12-06 and 2026-12-08)
- Requirement: SOT-IMG-004 in `docs/requirements/sketch_o_tron.md`, reworded as the code is (the owner's option C). SOT-DRAW-002 not changed. SOT-DRAW-001 (its reference to this request) and SOT-STO-003 ("ordered in batches") corrected in passing
- Decision: the owner's, 2026-12-08, "SOT-IMG-004: C" (the follow-up above); no ADR: no architecture changed
- Work: WORK-000134
- Evidence: VER-000142 (2026-12-06, blocked: the findings) and VER-000157 (2026-12-08, PASS: test run 20261208T225656-3790325; the scratch runs repeated on the current code; host only, nothing ran on the board)
- The two defects of option C: REQ-CHAT-20261206-018 (WORK-000141, VER-000155, commit 7cc54f9)
- Open: the completion. The work is done and committed, but the completion gate fails on the BLOCKED evidence record of 2026-12-06 (VER-000142), which stays linked to WORK-000134; an agent does not waive the gate (WORK-000134, "Escalation 2026-12-08": the owner's waiver, a superseding work record, or a change of the gate)
- Open, for the owner: whether SOT-DRAW-002's sentence "Blank paper is crossed only between parts no ink connects, as little as possible ... No shortage of memory relaxes the rule" should say that it holds tile by tile and part by part (WORK-000134, "SOT-IMG-004 and SOT-DRAW-002")
