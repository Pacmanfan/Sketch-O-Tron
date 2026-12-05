# Request: adding to this - I think some sort of 'movement planner' that would help avoid d

**Request ID:** REQ-CHAT-20261205-010
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T11:21:25-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> adding to this - I think some sort of 'movement planner' that would help avoid drawing across an image would be needed. This would prefer to draw across edges when moving from one point to another in a drawing

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: adding
  - evidence: 'adding' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Follow-up to REQ-CHAT-20261205-009 (the way in along the border, committed b99669f). Applies to the joins between strokes inside a drawing: core/drawing/planner.cpp joins strokes with a straight line (Connect::Shortest) or a curve (Artistic). Interpretation: a join that would cross open paper is routed along lines already drawn and along the area's border (the margin's line) when that is less visible.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Follow-up to REQ-CHAT-20261205-009 (the way in along the border, committed b99669f). Applies to the joins between strokes inside a drawing: core/drawing/planner.cpp joins strokes with a straight line (Connect::Shortest) or a curve (Artistic). Interpretation: a join that would cross open paper is routed along lines already drawn and along the area's border (the margin's line) when that is less visible.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000074
- Evidence: pending
