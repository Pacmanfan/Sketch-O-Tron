# WORK-000121: Board verification of the devtool fix recorded: evidence from the coordinator's measurements on firmware b8bb25d, BUILD_AND_TEST brought up to date

**Test-Run:** 20261206T135607-2025822
**Status:** completed
**Type:** DOCUMENTATION
**Request:** requests/processing/2026-12-06-record-the-board-verification--req-chat-20261206-004.md
**Requirements:** SOT-DIAG-002
**Evidence:** VER-000127

## Scope

REQ-CHAT-20261206-003 (commit b8bb25d, WORK-000120) made `firmware/devtool.py`
connect to the board without restarting it. It was verified on the host only
(VER-000125), and `docs/BUILD_AND_TEST.md` cited a measurement made before
the tool was changed, with pyserial's plain open. The coordinating session
has since checked the fixed tool on the board (firmware b8bb25d, 2026-12-06
13:40-13:58 EST) and wrote its measurements into this request.

In scope: an evidence record of those measurements, and the document's
paragraph brought up to date. No code change.

## Implementation

- `docs/BUILD_AND_TEST.md`, "Serial console and device helper": the
  paragraph "Measured on the board" now gives the fixed tool's results:
  connecting (4 of 4 `busy` runs, exit code 0, first call 0.15 s, the RAM
  state kept), restarting (`boot 45` ends with `ready:`, not the boot
  loader; `Device(reset=True)` too) and refusing (a prepared job: `busy`
  exit code 1, `boot` NOT RESTARTED, `boot --force` restarts). The earlier
  plain-open trial stays as the last sentence, named as such.
- `evidence/VER-000127-work-000121-pass.md`, with a copy of the conversion
  run's log (`evidence/VER-000127/quick-b8bb25d.log`).
- Not changed: VER-000125 and WORK-000120 (committed records of what was
  known then), the requirement SOT-DIAG-002 (its "Verified by" already names
  the board check and this document).

## Tests

- No test added: documents and evidence only.
- t2 for this request: the process and documentation audits (below).
- The board measurements are the coordinating session's, taken from the
  request's record. This work did not open the serial port and repeats none
  of them.

## Regression impact and documentation

- None on behaviour. `docs/BUILD_AND_TEST.md` is the only document changed.
- "A prepared job counts as in use" was looked at with the coordinator after
  the board check (a path left by an API conversion blocks `boot` until
  `--force`): kept, because the tool cannot tell such a path from a picture
  the owner is about to draw.

## Traceability

REQ-CHAT-20261206-004 -> SOT-DIAG-002 -> WORK-000121 -> VER-000127

## Transitions

- 2026-12-06T18:55:38.228508+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T18:56:58.568804+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
