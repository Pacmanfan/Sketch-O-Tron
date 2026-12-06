# Request: firmware/devtool.py restarts the board whenever it opens the serial port, also w

**Request ID:** REQ-CHAT-20261206-003
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-06T13:01:22-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> firmware/devtool.py restarts the board whenever it opens the serial port, also with Device(reset=False): the coordinator's 'is the board idle?' check before a flash restarted the board in the middle of the owner's drawing (job-0050, the history says 'interrupted'), which cannot be resumed, and the origin was lost. Fix devtool.py so that only an asked-for reset restarts the board.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: - (heuristic)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: Fix, cannot
  - evidence: 'cannot' [head]; 'Fix' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the coordinating session on the real board, 2026-12-06 about 12:50 EST, firmware 88cbcf7. Device.__init__ sets s.dtr = False and s.rts = False before open(); pyserial then releases DTR while RTS is still asserted, which pulls the ESP32's EN low through the auto-reset circuit. Measured: after every Device(reset=False) open the first 'api GET /status' takes 6.7 s (a boot) and a 'ready:' line follows; a second call takes 0.15 s. Opening with both lines left asserted (serial.Serial(port, 11

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the coordinating session on the real board, 2026-12-06 about 12:50 EST, firmware 88cbcf7. Device.__init__ sets s.dtr = False and s.rts = False before open(); pyserial then releases DTR while RTS is still asserted, which pulls the ESP32's EN low through the auto-reset circuit. Measured: after every Device(reset=False) open the first 'api GET /status' takes 6.7 s (a boot) and a 'ready:' line follows; a second call takes 0.15 s. Opening with both lines left asserted (serial.Serial(port, 115200), pyserial's default) does not restart it: 8 of 8 reconnects with the first call at 0.10 s and the workspace selection (RAM state) kept; releasing RTS first and DTR second also did not restart it in one try. The working helper is tmp/safedev.py (SafeDevice). Wanted: every devtool command that is not meant to reset (cmd, api, heap, bench steps that say so, ...) connects without restarting the board; reset stays an explicit action; a documented, safe 'is a drawing running?' check for use before any flash (docs/BUILD_AND_TEST.md, AGENTS.md Deployment says flash only when the operator made the board available); check what closing the port does (HUPCL is set on /dev/ttyUSB0); say in the docs that esptool and 'pio run -t upload' always restart the board. The owner was told.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000120
- Evidence: pending
