# Request: It would also be great if wecould incorporate this new optimized algorithm into 

**Request ID:** REQ-CHAT-20261205-017
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T13:40:19-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> It would also be great if wecould incorporate this new optimized algorithm into the sketch-o-tron firmware once you're done.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Recorded intent (2026-12-05, design stage, agent-dev-20261205143522-fd5e1a): port the PC vectorizer to the board so that a line drawing is made on the device for every picture and is the default look (owner: "line drawing wins every single time and should be the default"); a picture that has a PC drawing (SVG) keeps it. Stage 1 (WORK-000087, ADR-000215) decides the design by measurement on the 24 owner's pictures (resolution, fixed defaults against the search, input, device substitutes, routing, memory per stage with Wi-Fi off and on, flash) and writes the implementation plan (docs/audits/line-drawing-on-device.md); no code changes in this stage. Implementation steps 1-7 of that plan follow under this request, on the stroke IR of REQ-CHAT-20261205-018's audit step 4.1.
Conversational context: Follows REQ-CHAT-20261205-016 (to be done after it is complete; the statement was first appended there as a follow-up). The new optimized algorithm = the PC vectorizer of REQ-CHAT-20261205-016 (tools/vectorize/vectorize.py): centre-line tracing of thinned ink, outline plus hatching for broad black areas, XDoG lines for photos, and one continuous line routed to cross the least bare paper (spanning tree + odd-node pairing back along the ink + Euler path). On the device it must work within its memo

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-06T15:55:08.084811+00:00

> yes, waive should cover the WORK-000106



### Follow-up 2026-12-06T02:37:18.373549+00:00

> also remove 'One Line', 'Line Art', 'Sketch', and "outline + shading", they all look really bad



### Follow-up 2026-12-06T02:35:33.691790+00:00

> keep pattern, remove photo and halftone, fix the memory issues.



### Follow-up 2026-12-06T02:34:37.748416+00:00

> I want to be able to upload a photo via wifi - then convert it using the same 'lines' algorithm as run on the computer - on the device. Remove the 'Photo' style.



### Follow-up 2026-12-06T02:32:16.810064+00:00

> I was trying to look at the pagoda - and it showed me the line the first time - I then cycled through each style - and it failed with a memory error each time. I think we need to remove the photo, pattern,halftone drawing styles. We still have memory issues we need to address. I want to be able to prepare the 'Lines' style on the device and use that as the default - even if it means removing other drawing styles. How is photo and patterns different? they look very similar. / where do we stand with the computer generated lines algorithm being put on the device?



### Follow-up 2026-12-06T01:55:15.775756+00:00

> Waive all three (the owner's answer, 2026-12-05, to: three work records can't close because an old linked test run failed only on the README length and a racy panel test, both fixed; their tests pass on the current code; waive, change the gate, or leave them open?)



### Follow-up 2026-12-05T19:24:36.475575+00:00

> there is almost no comparison between line drawing and crosshatch - line drawing wins every single time and should be the default on the device



### Follow-up 2026-12-05T19:23:19.970788+00:00

> the board that we have been using is the one we will continue to use - ignore the prompts' board id - it is inaccurate. go with other recommendations. Do what you need to do to make room and to optimize for memory. I very much want the more accurate drawings and the supporting algorithm on the board.


## Follow-up Context

Follows REQ-CHAT-20261205-016 (to be done after it is complete; the statement was first appended there as a follow-up). The new optimized algorithm = the PC vectorizer of REQ-CHAT-20261205-016 (tools/vectorize/vectorize.py): centre-line tracing of thinned ink, outline plus hatching for broad black areas, XDoG lines for photos, and one continuous line routed to cross the least bare paper (spanning tree + odd-node pairing back along the ink + Euler path). On the device it must work within its memory (SOT-STO-003) on the stored 160 px pictures.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (design stage first; implementation in the steps of docs/audits/line-drawing-on-device.md §9)
- Requirement: SOT-IMG-006, SOT-GAL-007, SOT-STO-003, SOT-PERF-001, SOT-IMG-007 (new in step 2; the others unchanged in the design stage; step 5 changes SOT-UI-012, SOT-IMG-006 or a new SOT-IMG requirement, SOT-GAL-003, SOT-STO-003)
- Decision: ADR-000215, ADR-000216 (stroke IR v1)
- Work: WORK-000087 (design stage), WORK-000090 (step 1, stroke IR v1), WORK-000091 (step 2, centre lines), WORK-000092 (step 3, tone producer), WORK-000093 (step 4, route), WORK-000094 (step 5, wiring and the default), WORK-000095 (step 6, accuracy of record), WORK-000099, WORK-000100, WORK-000106, WORK-000108, WORK-000110, WORK-000112, WORK-000113, WORK-000114
- Evidence: VER-000090, VER-000092, VER-000093, VER-000094, VER-000095, VER-000096, VER-000097
