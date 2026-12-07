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
- Requirement: SOT-IMG-004 in `docs/requirements/sketch_o_tron.md`: NOT changed (see the work record's Escalation)
- Decision: none; one is needed from the owner
- Work: WORK-000134 (needs-review)
- Evidence: VER-000142 (blocked: the findings; no test run, nothing but the request's records changed)
- Open: the owner's choice between the exception worded as the code is, the same result at any memory for the looks, or the exception with the two small defects fixed
