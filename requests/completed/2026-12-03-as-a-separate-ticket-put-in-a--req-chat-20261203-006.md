# Request: as a separate ticket - put in a 'build guide' that covers all aspects of the 3d 

**Request ID:** REQ-CHAT-20261203-006
**Source:** chat
**Type:** DOCUMENTATION
**Priority:** HIGH
**Created:** 2026-12-03T00:49:24-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> as a separate ticket - put in a 'build guide' that covers all aspects of the 3d models used, assembly instructions, wiring diagrams, all explained in plain engligh with screen shots, diagrams, exploded views, potentially animations.Ensure it is a step-by-step build guide layed out in a professional fashion.  Generate a BOM (plastic case + models, CYD, stepper drivers/motors, IO extender , switch,jack, etc...)

## Classification

- Type: DOCUMENTATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: DOCUMENTATION (override)
  - final_type: DOCUMENTATION
  - heuristic_type: DOCUMENTATION (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as documentation: diagrams, guide
  - evidence: 'diagrams' [head]; 'diagrams' [head]; 'guide' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate documentation per classification; derive requirement and verify.
Conversational context: Owner, 2026-12-03, separate from the user manual (REQ-CHAT-20261203-005). Sources: hardware/cad (OpenSCAD models, exports, documentation), hardware/electrical/v3 (wiring.py, wiring diagram, README), hardware/models.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-03T05:50:12.128933+00:00

> In the build guide - mention that many of these parts can be salvaged from old 3d printers.


## Follow-up Context

Owner, 2026-12-03, separate from the user manual (REQ-CHAT-20261203-005). Sources: hardware/cad (OpenSCAD models, exports, documentation), hardware/electrical/v3 (wiring.py, wiring diagram, README), hardware/models.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000057
- Evidence: pending
