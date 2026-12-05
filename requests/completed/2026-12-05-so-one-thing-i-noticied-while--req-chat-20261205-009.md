# Request: So - one thing I noticied while drawing some of these images with the device is 

**Request ID:** REQ-CHAT-20261205-009
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T11:11:10-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> So - one thing I noticied while drawing some of these images with the device is that the first move will go from the upper left origin and draw intrusively across the screen - making a line before it gets to the first drawing point. What I want is for the device to move along the edges to the spot closest to the starting point before going into the screen. Also - if we could choose a starting point somewhere close to the edge of the screen, that would be best. make those chnages.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: REFACTOR (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests REFACTOR: request statement is framed as refactor: move along the edges to the)
  - evidence: 'I want' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Received while REQ-CHAT-20261205-008 (gallery) was in progress. Current planner (core/drawing/planner.cpp planPathTo): origin (0,0) -> diagonal to the picture area's corner (m,m) -> straight connector to the first stroke, which crosses the picture. Owner rule: the stylus stays inside the margin; edge scraping causes missed steps, so 'along the edges' is taken as the border of the drawing area (the margin line).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Received while REQ-CHAT-20261205-008 (gallery) was in progress. Current planner (core/drawing/planner.cpp planPathTo): origin (0,0) -> diagonal to the picture area's corner (m,m) -> straight connector to the first stroke, which crosses the picture. Owner rule: the stylus stays inside the margin; edge scraping causes missed steps, so 'along the edges' is taken as the border of the drawing area (the margin line).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000073
- Evidence: pending
