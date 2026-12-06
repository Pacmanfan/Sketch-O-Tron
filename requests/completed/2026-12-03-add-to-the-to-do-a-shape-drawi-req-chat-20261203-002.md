# Request: Add to the to-do - a shape drawing mode - where a user can move the cursor manua

**Request ID:** REQ-CHAT-20261203-002
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-03T00:31:26-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Add to the to-do - a shape drawing mode - where a user can move the cursor manually, then choose a shape and draw it centered around thier position.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Add, user can
  - evidence: 'Add' [head]; 'user can' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.

Intent (recorded 2026-12-06 by agent Heron): a shape mode on the touchscreen's Manual Control. The user jogs the stylus, opens Shapes, picks a shape (circle, square, triangle, star, heart) and a size in millimetres, and the device draws it centred on the stylus as one continuous movement through the motion engine's queue (never as separate jogs):

- the path goes from the centre straight to the outline's nearest point (the only line over blank paper), once around the closed outline, and back along the same line to the centre, so the stylus ends where it started, ready for another (e.g. concentric) shape;
- the whole path, the radius line included, must lie inside the drawing area less the edge safe zone and inside the travel limits; otherwise the request is refused with the largest size that fits there, never clipped;
- the points come from a small parametric description, a few per segment as the queue drains (no point array);
- everything goes through `Application` (control authority, valid position, idle motion); the simulator runs the same code; a stopped or interrupted shape is never continued.

Sizes in millimetres need a scale the machine does not have yet: a machine setting `mm_per_unit` (an optional settings key; files without it load with the default). Browser API: `POST /manual/shape` and `GET /manual/shape`.
Conversational context: Owner, during V3 calibration on the real machine (2026-12-03): after a 40 mm test circle drawn around the centre of the area. The shapes should be drawn as continuous motion (a path through the motion planner), not as separate jogs.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner, during V3 calibration on the real machine (2026-12-03): after a 40 mm test circle drawn around the centre of the area. The shapes should be drawn as continuous motion (a path through the motion planner), not as separate jogs.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (2026-12-06)
- Requirement: SOT-UI-005, SOT-NET-001, SOT-CFG-001 (extended), SOT-DRAW-002 (the margin); decision ADR-000223
- Work: WORK-000119
- Evidence: pending
