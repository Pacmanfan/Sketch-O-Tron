# Request: Gallery pictures on the board don't get the no-lift rule (follows REQ-CHAT-20261

**Request ID:** REQ-CHAT-20261206-002
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-06T02:49:40-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Gallery pictures on the board don't get the no-lift rule (follows REQ-CHAT-20261206-001), reported by the coordinator after flashing 214c9e0. The owner's 24 pictures on the board carry SVGs attached from the card's gallery (REQ-020/021, Application::linkSeededGalleryPictures), made by the OLD vectorizer and drawn as written: Celtic Knot with its own settings on 214c9e0 gives 17,154 movements, 71,556 units, exactly as before. build/gallery is stale (Dec 5 23:15, before 214c9e0), and the board only attaches an SVG when a linked artwork has none. Needed: rebuild build/gallery from the new examples/gallery/svg; make the board replace a linked artwork's SVG when the card's gallery holds a different one for that picture (content hash or version), keeping its settings, with a log line and a test; check the new SVG sizes against the device's limits (the gallery went from 3.6 MB to 7.4 MB) and test the largest one under the embedded limits. The owner will then copy build/gallery to the card.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests BUG: request statement is framed as bug: stale)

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
- Work: WORK-000111
- Evidence: pending
