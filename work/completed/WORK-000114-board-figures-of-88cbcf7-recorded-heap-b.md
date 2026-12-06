# WORK-000114: Board figures of 88cbcf7 recorded: heap beside AP-on conversions and the phone flow confirmed on the board

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Decision:** ADR-000219
**Evidence:** VER-000120

## Scope

Board figures of 88cbcf7 recorded: heap beside AP-on conversions and the phone flow confirmed on the board

## Implementation

The coordinator's board run of 88cbcf7 (env cyd-i2c100,
`tmp/memtest/{xhatch,quick,jobtest,upload,apmap,apcycle}-88cbcf7.log`; the board is the
coordinator's, not touched here) is recorded in the current documentation; no code changes.

- Failed allocations 0 in every script; every conversion ok.
- Lowest free heap during Lines with the access point on: quick 6,200 (f2023eb 3,504), upload
  14,624 (5,164), apcycle 13,300 (2,476). Wi-Fi off: 21,536 / 23,584 / 23,816 (f2023eb
  14,180-14,328).
- Phone flow: after the upload, its Lines and AP off the largest block was 59,380 (f2023eb
  31,732), 55,284 with F-1 Jet's looks as well; the upload's next Lines at full size (8,582
  movements). Quick: largest 61,428 after AP off.
- jobtest: POST /jobs, header 7,307 B, validate, load, clear, delete; the 16 jobs unchanged.
- The Picture place block by block (`heapmap 3ffebe7c 20480`, apcycle): free 20,480 before the
  upload; after it one used block of 24 B (40 with the poisoning header) at 3ffec86c (2,544 B
  into the place), free 2,540 and 17,892 on either side; it stays after AP off; the Picture
  buffer (20,160 B) is made again right after it at 3ffec898. The listings did print their
  blocks in `apcycle-88cbcf7.log` (lines 65-68, 116-121, ...), not only the header.
- Crosshatch: sot-process stack never used 1,732 of 12,288 B (xhatch).

Files: `docs/PERFORMANCE.md` (new section "After the board run of 88cbcf7"; the f2023eb
section's "to measure" / "still open" pointed to it), `docs/KNOWN_LIMITATIONS.md` (problem 1
paragraph: board figures, "Open on the model"; phone flow paragraph: closed on 88cbcf7),
ADR-000219 addendum "after the board run of 88cbcf7".

## Tests

- No tests added: documentation of board measurements only. The board figures come from the
  coordinator's runs on the board (not run here); the logs are under `tmp/memtest/*-88cbcf7.log`.
- t2 on the request's code (unchanged since 88cbcf7): sot_unit 246, sot_integration 89,
  sot_simulator 35, sot_image_regression 4, sot_web 28, sot_firmware/build, the audits; PASS.

**Test-Run:** 20261206T064436-630878 (t2, PASS)

## Regression impact and documentation

- Documentation only; no behaviour changes. Still open: the 3:2 picture's edge mask beyond the
  tier's measured needs on the host model (previous rounds); the 24-byte block's owner (not the
  application's, contents do not name it; harmless to the Picture buffer).
- REQ-CHAT-20261205-017 is not completed here: its completion waits for the owner's decision on
  WORK-000106 (coordinator), no waiver applied.

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-DIAG-001 -> ADR-000219 -> WORK-000114 -> VER-000120

## Transitions

- 2026-12-06T11:43:05.240888+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T11:47:16.984673+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
