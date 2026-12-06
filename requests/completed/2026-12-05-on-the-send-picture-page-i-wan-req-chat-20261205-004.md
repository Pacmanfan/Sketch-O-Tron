# Request: on the send picture page - I want the browser address to addtionally be a QR cod

**Request ID:** REQ-CHAT-20261205-004
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T00:57:18-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> on the send picture page - I want the browser address to addtionally be a QR code on screen next to the address.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: I want
  - evidence: 'I want' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Simple mode's phone upload page (kiosk 'send picture' screen on the touchscreen, ui/cyd/ui_kiosk.cpp) shows the browser address (http://192.168.4.1/...). Add a QR code of that address next to it. Raised while the phone could not load the page (being investigated).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Simple mode's phone upload page (kiosk 'send picture' screen on the touchscreen, ui/cyd/ui_kiosk.cpp) shows the browser address (http://192.168.4.1/...). Add a QR code of that address next to it. Raised while the phone could not load the page (being investigated).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: a QR code of exactly the browser address shown, beside it, on the simple mode's phone upload screen (touchscreen, device and simulator alike); no Wi-Fi-join code without asking
- Requirement: SOT-UI-011 (extended)
- Work: WORK-000116
- Evidence: VER-000122
