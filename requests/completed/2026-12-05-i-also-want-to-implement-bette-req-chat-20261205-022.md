# Request: I also want to implement better retainment of where the cursor is at all times a

**Request ID:** REQ-CHAT-20261205-022
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-05T21:49:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> I also want to implement better retainment of where the cursor is at all times and have it survive a reboot. The suer should be able to power on the machine, click the 'home' button and have the machine be ready to draw. I still want the manual set origin option and manual controls

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: implement, should be able to, want to
  - evidence: 'want to' [head]; 'implement' [head]; 'should be able to' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Today the position is invalid after every start ('No drawing origin has been set since start-up'); goToOrigin exists (ui_work.cpp, ui_kiosk.cpp, api.cpp) but needs a valid position. Constraints that stay: SOT-POS-001 (physical step counters are never reset or rewritten; an origin changes only the logical frame), SOT-POS-002 (travel limits, uncertain position invalidated), SOT-PROD-004 (an interrupted drawing is never resumed), the 20-unit edge zone, memory on the device. Requested by the owner w

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Today the position is invalid after every start ('No drawing origin has been set since start-up'); goToOrigin exists (ui_work.cpp, ui_kiosk.cpp, api.cpp) but needs a valid position. Constraints that stay: SOT-POS-001 (physical step counters are never reset or rewritten; an origin changes only the logical frame), SOT-POS-002 (travel limits, uncertain position invalidated), SOT-PROD-004 (an interrupted drawing is never resumed), the 20-unit edge zone, memory on the device. Requested by the owner while the memory work (REQ-017/018) is in progress.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000102
- Evidence: pending
