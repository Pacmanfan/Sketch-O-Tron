# Request: With a real phone joined to the board's access point and the page open, loading 

**Request ID:** REQ-CHAT-20261206-014
**Source:** chat
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T22:56:02-05:00
**Status:** completed
**Attachments:** - `tmp/phonemem/board-state-2026-12-06-2254.txt`

## Original User Statement

> With a real phone joined to the board's access point and the page open, loading a gallery picture from the page fails with a memory error. Owner at the board, 2026-12-06, firmware f39efa7 (stock libraries), verbatim: 'I connected with the qr code. I keep getting errors on the web page about memory. I'm loading the cat and getting a memory error.' The coordinator's read-only readings a few minutes later (attached, tmp/phonemem/board-state-2026-12-06-2254.txt): failed allocations 314, the last one 25,600 bytes in loopTask, decoded as Gallery::loadGray -> readGrayFile -> GrayImage::create -> scratchAllocate -> malloc (core/storage/library.cpp:44, 'Not enough memory to load the image'); the last conversion's stage lines all show 'largest block at its end 15348' (a Lines conversion that did finish: frame, lines, route, plan, done; route's lowest free 11,384); lowest free since start reads 1,896; with Wi-Fi off again the heap is free 104,204 / largest 51,188 and nothing fails. So the measured fact is: a 25,600-byte picture buffer (160 x 160 grey) was asked for when no free block of that size existed, at least once and probably many of the 314 times. Not known: the sizes of the other 313 failed allocations and what repeated them (the page retrying, the touchscreen's screen, thumbnails), the exact text the page showed, how small the largest block was at the moment of each failure, and how many connections the phone's browser held. The coordinator's own tests did not show this because they used curl as the phone and selected the picture over the serial port: with the access point on and nobody joined the largest block was 45,044 and a gallery picture loaded. Related measurements: on the stock libraries the state 'access point on, card mounted, after an upload' had a largest block of 27,636 and 15,348 in two runs, and the firmware with the rebuilt libraries (REQ-CHAT-20261206-007, ADR-000225) had 61,428 and 59,380 in the same state, so that candidate may remove the cause; that is an inference, not tested with a phone. Expected: with a phone joined and the page open, picking any gallery picture from the page works, at a reduced size with a note if memory is short, as a photo's conversion already does; an allocation that cannot succeed is not retried hundreds of times; and the message on the page says what the person can do. Find the cause in the code (what holds the memory while a phone's browser is connected; why the picture needs one block of 25,600 bytes at that moment; what retries), reproduce it without the owner's phone if possible (a real browser on the PC joined to the access point, not curl), fix it for the stock libraries as well as the candidate, and give the coordinator the board sequence that confirms it.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: failed, fails, failure
  - evidence: 'fails' [head]; 'failed' [head]; 'fails' [head]; 'failed' [head]; 'failure' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-09T02:38:06.109351+00:00

> The browser page shows "Cannot read properties of null (reading 'artworks')" when the device's answer to a request it makes for itself is cut short. Seen once on the board on 2026-12-07 (fifth image of REQ-CHAT-20261206-014, shipped libraries, a session of seven pictures with a browser joined to the access point): GET /api/v1/artworks?filter=all was answered 507 at 92.7 s; the page asked again as designed, and 2.8 s later the notice appeared when Fern was chosen (log: tmp/memtest/phoneflow-fix5-stock-wide-browser.log, lines 22 to 24; to be copied into the evidence of WORK-000133). Reading of ui/web/app.js: api() returns null when an answer has a success status but a body that is not JSON (r.json() throws and is swallowed, r.ok is true), and loadArtwork() then reads .artworks of null. Expected: an answer the page cannot read is a failure like any other: for a GET the page asks again as it does after 507, and what the person sees, if anything, is a sentence about the device, never a script error. Not verified: that the second answer really was a 200 with a cut body (the browser log shows only the 507 and the notice), and what the device sent. Scope: ui/web/app.js (every place that reads a field of api()'s result), tests/web/e2e.mjs; find out on the device side whether a response can be sent with a success status and no complete body when memory runs out, and say so in docs/KNOWN_LIMITATIONS.md if it can.


## Follow-up Context


## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000133
- Evidence: pending
