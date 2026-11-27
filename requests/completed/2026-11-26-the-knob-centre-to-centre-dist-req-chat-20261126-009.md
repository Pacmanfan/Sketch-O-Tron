# Request: The knob centre-to-centre distance in the attachment CAD is wrong. The owner mea

**Request ID:** REQ-CHAT-20261126-009
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-11-26T23:25:45-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The knob centre-to-centre distance in the attachment CAD is wrong. The owner measured it several times on the real Etch A Sketch: about 189.5 mm (2026-11-26). The model uses 188.88 mm, the reference value 190.38 less an estimated 1.5 mm from the first body print, not a measurement. Set knob_spacing to the measured 189.5 [V], regenerate the checks, renderings and drawings, and update the dimension documents.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: wrong
  - evidence: 'wrong' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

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

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000031
- Evidence: pending
