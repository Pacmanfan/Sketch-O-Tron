# Request: The browser page shows "Cannot read properties of null (reading 'artworks')" whe

**Request ID:** REQ-AUTO-20261208-001
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-08T21:38:23-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The browser page shows "Cannot read properties of null (reading 'artworks')" when the device's answer to a request it makes for itself is cut short. Seen once on the board on 2026-12-07 (fifth image of REQ-CHAT-20261206-014, shipped libraries, a session of seven pictures with a browser joined to the access point): GET /api/v1/artworks?filter=all was answered 507 at 92.7 s; the page asked again as designed, and 2.8 s later the notice appeared when Fern was chosen (log: phoneflow-fix5-stock-wide-browser.log, lines 22 to 24, in the evidence of WORK-000133). Reading of ui/web/app.js: api() returns null when an answer has a success status but a body that is not JSON (r.json() throws and is swallowed, r.ok is true), and loadArtwork() then reads .artworks of null. Expected: an answer the page cannot read is a failure like any other: for a GET the page asks again as it does after 507, and what the person sees, if anything, is a sentence about the device, never a script error. Not verified: that the second answer really was a 200 with a cut body (the browser log shows only the 507 and the notice), and what the device sent. Scope: ui/web/app.js (every place that reads a field of api()'s result), tests/web/e2e.mjs; find out on the device side whether a response can be sent with a success status and no complete body when memory runs out, and say so in docs/KNOWN_LIMITATIONS.md if it can.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: is not
  - evidence: 'is not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found while closing REQ-CHAT-20261206-014 (WORK-000133) on 2026-12-08; the same text was first appended to that request as a follow-up by mistake (--follow-up); this ticket is where it is tracked.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found while closing REQ-CHAT-20261206-014 (WORK-000133) on 2026-12-08; the same text was first appended to that request as a follow-up by mistake (--follow-up); this ticket is where it is tracked.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000144
- Evidence: pending
