# Request: let's redesign v2 to use the same motors that we're using now - the nema 17 size

**Request ID:** REQ-CHAT-20261208-001
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-08T20:14:57-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> let's redesign v2 to use the same motors that we're using now - the nema 17 size instead of the smaller 14 ones. the kickstand needs to be thicker and sturdier. It also needs a way to ensure it doesn't swing too wide open. update designs and show again.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests BUG: request statement is framed as bug: doesn't)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Owner, 2026-12-08, after seeing the V2 concept model and its renderings (REQ-CHAT-20261207-002, WORK-000136, hardware/cad_v2/). This settles the open motor decision of concept_v2.md section 12 item 1: V2 is drawn with the owned motors (measured 41.75 mm square, 37.75 mm long, shaft 5 x 20 mm, boss 22 x 2 mm), not NEMA 14. Still a concept on stated assumptions: nothing printable.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner, 2026-12-08, after seeing the V2 concept model and its renderings (REQ-CHAT-20261207-002, WORK-000136, hardware/cad_v2/). This settles the open motor decision of concept_v2.md section 12 item 1: V2 is drawn with the owned motors (measured 41.75 mm square, 37.75 mm long, shaft 5 x 20 mm, boss 22 x 2 mm), not NEMA 14. Still a concept on stated assumptions: nothing printable.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000139
- Evidence: pending
