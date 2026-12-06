# Request: I'm looking at the gallery art right now, I chose the the ancient tree - and the

**Request ID:** REQ-CHAT-20261205-021
**Source:** chat
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-05T21:07:43-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> I'm looking at the gallery art right now, I chose the the ancient tree - and then line art. This looks nothing like the line art in the web page of evidence

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: After flashing master (a04ca89 code) the boot log showed no 'linked to it' and no 'Added the line drawing' lines: the 22 pictures seeded by the format-1 firmware still carry their gallery:<id> link (written to their record; the loader before 5e05399 only ignored it) AND a PNG original, so linkSeededGalleryPictures (unlinked pictures only) and the start-up upgrade loop (copies without an original only) both skip them. Choosing Ancient Tree in the Gallery opened the existing art-0009 rather than a

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

After flashing master (a04ca89 code) the boot log showed no 'linked to it' and no 'Added the line drawing' lines: the 22 pictures seeded by the format-1 firmware still carry their gallery:<id> link (written to their record; the loader before 5e05399 only ignored it) AND a PNG original, so linkSeededGalleryPictures (unlinked pictures only) and the start-up upgrade loop (copies without an original only) both skip them. Choosing Ancient Tree in the Gallery opened the existing art-0009 rather than adding a copy, which happens only for a linked copy. Fix: a linked gallery copy with a raster original, whose gallery picture has a line drawing, loses that original (the gallery holds it) and then gets the drawing and the Lines look. Follows REQ-CHAT-20261205-020.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000098
- Evidence: pending
