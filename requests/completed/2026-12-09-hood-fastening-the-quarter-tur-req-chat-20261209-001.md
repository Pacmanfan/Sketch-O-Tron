# Request: Hood fastening: the quarter-turn locks are replaced by two bought M3 knurled thu

**Request ID:** REQ-CHAT-20261209-001
**Source:** chat
**Type:** INVESTIGATION
**Priority:** NORMAL
**Created:** 2026-12-09T10:46:06-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Hood fastening: the quarter-turn locks are replaced by two bought M3 knurled thumb screws. - make these 3d printed. Dash fastening: two screws hidden under the hood's front edge, plus magnets at the nose. - what size magnets are required. I have some already and my wish to redesign to the size I have. Also - ensure that all posts requireing a m3 screw have a matching threaded insert area - this was an issue with almost all posts on the previous design

## Classification

- Type: INVESTIGATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: - (heuristic)
  - final_type: INVESTIGATION
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: no classifiable statement; recorded for investigation

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate investigation per classification; derive requirement and verify.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-09T16:51:09.829422+00:00

> Owner's answers (2026-12-09): magnets on hand, measured: 7.93 x 1.7 mm, 5.9 x 3 mm and 9.95 x 1.75 mm - "choose a size that fits". Redraw all twelve magnets (dash nose and kickstand). Hood thumb screws: a printed knob on an ordinary M3 screw, into the brass insert in the hood's lug.


## Follow-up Context


## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000147
- Evidence: pending
