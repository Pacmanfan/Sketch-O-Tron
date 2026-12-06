# Request: so - the device cannot 'lift' and stop drawing - so it is important that the alg

**Request ID:** REQ-CHAT-20261206-001
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-06T00:08:29-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> so - the device cannot 'lift' and stop drawing - so it is important that the algorithm retrace it's steps to a common point before mving in another direction - we need to preserve not drawing in areas that have not been drawn in already.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests BUG: request statement is framed as bug: cannot)
  - evidence: 'need to' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Owner chat 2026-12-06. Make the no-lift join rule strict: retrace over existing ink to a common point instead of drawing new lines over blank paper; blank paper only between truly disconnected parts (minimal bridges, counted); no memory fallback may relax it (replaces the straight-join fallback of REQ-CHAT-20261205-017); applies to Lines, Pattern, Crosshatch and vector drawings. Extends SOT-DRAW-002 and SOT-IMG-007.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner chat 2026-12-06. Make the no-lift join rule strict: retrace over existing ink to a common point instead of drawing new lines over blank paper; blank paper only between truly disconnected parts (minimal bridges, counted); no memory fallback may relax it (replaces the straight-join fallback of REQ-CHAT-20261205-017); applies to Lines, Pattern, Crosshatch and vector drawings. Extends SOT-DRAW-002 and SOT-IMG-007.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: the no-lift join rule made strict (see Inferred Intent): retrace over ink, blank paper only between parts no ink connects (shortest bridges, counted), no memory fallback, every look and the gallery's SVG line drawings
- Requirement: SOT-DRAW-002, SOT-IMG-007 (extended), SOT-STO-003 (fallback clause removed) in docs/requirements/sketch_o_tron.md
- Decision: ADR-000220
- Work: WORK-000107
- Evidence: VER-000112
