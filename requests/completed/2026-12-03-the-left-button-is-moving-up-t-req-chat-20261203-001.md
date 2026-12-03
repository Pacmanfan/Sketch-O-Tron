# Request: the left button is moving up, the down button is moving left. I moved the positi

**Request ID:** REQ-CHAT-20261203-001
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-03T00:12:37-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> the left button is moving up, the down button is moving left. I moved the position to the top left. I clicked the set Origin button. I you swap the controls / axis and we go to the bottom right for the next calibration point.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: V3 calibration on the real Etch A Sketch: the X motor turns the vertical knob and the Y motor the horizontal knob (reversed). Add a machine setting that swaps the motor axes (swap_xy) so the drawing axes, jogs and touchscreen arrows match the toy, then reflash the CYD.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

V3 calibration on the real Etch A Sketch: the X motor turns the vertical knob and the Y motor the horizontal knob (reversed). Add a machine setting that swaps the motor axes (swap_xy) so the drawing axes, jogs and touchscreen arrows match the toy, then reflash the CYD.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000052
- Evidence: pending
