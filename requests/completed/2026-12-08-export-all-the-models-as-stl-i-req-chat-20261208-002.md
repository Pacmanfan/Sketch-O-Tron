# Request: export all the models as stl into a new directory

**Request ID:** REQ-CHAT-20261208-002
**Source:** chat
**Type:** INVESTIGATION
**Priority:** NORMAL
**Created:** 2026-12-08T22:27:40-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> export all the models as stl into a new directory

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
Conversational context: The owner, 2026-12-08, in the chat, after asking "where are we with the new models?" and being shown the state of the V2 case concept (hardware/cad_v2, SOT-MECH-011: complete concept model on the owned motors, nothing exported as a printable part because the model rests on assumed values). Coordinator's reading: "the models" are the V2 concept's parts; V1's concept STLs already exist in hardware/cad/exports/concept-stl. hardware/cad_v2/build_v2.py check fails today on any STL under hardware/cad_

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

The owner, 2026-12-08, in the chat, after asking "where are we with the new models?" and being shown the state of the V2 case concept (hardware/cad_v2, SOT-MECH-011: complete concept model on the owned motors, nothing exported as a printable part because the model rests on assumed values). Coordinator's reading: "the models" are the V2 concept's parts; V1's concept STLs already exist in hardware/cad/exports/concept-stl. hardware/cad_v2/build_v2.py check fails today on any STL under hardware/cad_v2/, so the rule is changed by this request.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000142
- Evidence: pending
