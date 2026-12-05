# Request: The conversion from raster to line is not working very well. We need to support 

**Request ID:** REQ-CHAT-20261205-016
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T12:59:29-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The conversion from raster to line is not working very well. We need to support SVG images, and have a set of default SVG images. I would prefer to keep all the images that I provided (the 24) and convert them to SVG, upload them to the card so they are ready. I think we can do a better job pre-converting the images to SVG on this computer. Go ahead and do that. I want to see a side by side comparision of the original artwork and the SVG conversion. Iterate through this and measure error to ensure the conversion process is accurate. Do some web research to see best methods

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: - (heuristic)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: I want, need to
  - evidence: 'need to' [head]; 'I want' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Owner, chat, 2026-12-05, after REQ-CHAT-20261205-015 (all 24 owner pictures as gallery starters, gallery format 2). The device converts rasters to a stylus path with eight looks (core/image, core/application/pipeline); ADR-000212 rejected an SVG renderer on the device. The owner's 24 pictures are examples/artwork/*.jpg, catalogued in examples/gallery/catalog.json.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-05T18:40:06.927776+00:00

> It would also be great if wecould incorporate this new optimized algorithm into the sketch-o-tron firmware once you're done.


## Follow-up Context

Owner, chat, 2026-12-05, after REQ-CHAT-20261205-015 (all 24 owner pictures as gallery starters, gallery format 2). The device converts rasters to a stylus path with eight looks (core/image, core/application/pipeline); ADR-000212 rejected an SVG renderer on the device. The owner's 24 pictures are examples/artwork/*.jpg, catalogued in examples/gallery/catalog.json.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000081
- Evidence: pending
