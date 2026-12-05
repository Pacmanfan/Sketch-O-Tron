# Request: The documentation of the gallery line drawings is incorrect: tools/vectorize/REA

**Request ID:** REQ-CHAT-20261205-019
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-05T14:08:22-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The documentation of the gallery line drawings is incorrect: tools/vectorize/README.md, docs/ART_GALLERY.md, requirement SOT-GAL-007 and evidence VER-000083 state that every drawing has precision >= 0.96 and recall >= 0.95 within 0.5 mm, but the measured minima in examples/gallery/svg/measures.tsv are 0.958 (impossible-triangle) and 0.946 (seashell). Correct the statements to the measured values.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: DOCUMENTATION (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests DOCUMENTATION: request statement is framed as documentation: README, docs, documentation)
  - evidence: 'incorrect' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent after committing REQ-CHAT-20261205-016 (c9e093d), while building the comparison page: the search log prints precision and recall with two decimals, and those rounded values were copied into the documents. Evidence: examples/gallery/svg/measures.tsv (impossible-triangle precision 0.958, seashell recall 0.946).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent after committing REQ-CHAT-20261205-016 (c9e093d), while building the comparison page: the search log prints precision and recall with two decimals, and those rounded values were copied into the documents. Evidence: examples/gallery/svg/measures.tsv (impossible-triangle precision 0.958, seashell recall 0.946).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000082
- Evidence: pending
