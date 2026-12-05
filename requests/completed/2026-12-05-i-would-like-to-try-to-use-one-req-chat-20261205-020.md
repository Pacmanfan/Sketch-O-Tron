# Request: I would like to try to use one of the better line drawings now - Do I need to co

**Request ID:** REQ-CHAT-20261205-020
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-05T14:32:32-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> I would like to try to use one of the better line drawings now - Do I need to copy them over? I do not see them on the device yet

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests FEATURE: request statement is framed as feature: need to, would like)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent on the board, 2026-12-05, right after flashing 8240941 (firmware of c9e093d) and copying the gallery with the 24 line drawings to the card. Boot log tmp/boot-8240941.log; artwork list over serial: art-0006..art-0028 (the owner's 22 pictures other than Stone Bridge, uploaded earlier as PNG, original_format png, no gallery link) stay without their line drawings; only the newly added starter Stone Bridge (art-0030) has one. The start-time upgrade of REQ-CHAT-20261205-016 (core/ap

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent on the board, 2026-12-05, right after flashing 8240941 (firmware of c9e093d) and copying the gallery with the 24 line drawings to the card. Boot log tmp/boot-8240941.log; artwork list over serial: art-0006..art-0028 (the owner's 22 pictures other than Stone Bridge, uploaded earlier as PNG, original_format png, no gallery link) stay without their line drawings; only the newly added starter Stone Bridge (art-0030) has one. The start-time upgrade of REQ-CHAT-20261205-016 (core/application/app.cpp) only covers copies with parent gallery:<id> and no original. The owner asked to try the line drawings on the device and does not see them.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000083
- Evidence: pending
