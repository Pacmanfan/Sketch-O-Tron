# Request: Design a 3D printed name label for the machine in a very 1950s retro font (but r

**Request ID:** REQ-CHAT-20261201-001
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-01T19:54:52-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Design a 3D printed name label for the machine in a very 1950s retro font (but readable). The text says "Sketch-O-Tron" on the first line and "3000" on the second line (centered), on a thin backing that holds all the letters together. The owner sets the colour by height so the letters contrast with the backing. Design and show several font options. It fits the space on the front below the SD card and above the barrel jack/power switch, approximately 100 mm long.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Design
  - evidence: 'Design' [head]; 'Design' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.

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
- Work: WORK-000045
- Evidence: pending
