# WORK-000110: Conversion memory after the board run of 44e3399: the radio's room beside a line arena with the access point on, Lines never fails on a split heap, the Picture buffer made again at once

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Decision:** ADR-000219
**Evidence:** VER-000115

## Scope

Conversion memory after the board run of 44e3399: the radio's room beside a line arena with the access point on, Lines never fails on a split heap, the Picture buffer made again at once

## Implementation

The board's run of 44e3399 (env cyd-i2c100, `tmp/memtest/quick-44e3399.log`,
`upload-44e3399.log`, `apmap-44e3399.log`): Lines at Tier 1 with the Wi-Fi off in every order
(free 106,996, largest 61,428 after each); open: (1) the lowest free heap during Lines with the
access point on 3,208-3,628 B (the coordinator's target at least 4 KB, 8 KB comfort); (2) after
conversions with the access point on, switching it off left the largest block at 29,684 B
(18,420 after the phone upload's Lines) and the next Lines read its picture at 129 x 86 px.

- `core/application/app.cpp`: with the access point on a line arena keeps `kRadioHeapKeep`
  (2 KB) more beside it than the network's share, and an arena large enough for Tier 1 only
  with `kWideHeapKeep` (6 KB) more again, else it is held just below Tier 1's least (Tier 3)
  (problem 1: the radio's frames come from the heap during the conversion). A line drawing
  gets a fourth attempt: after the arena and the heap at its working width it is made at the
  reduced width (`lowMemoryWorkingWidth`, noted) instead of failing ("Not enough memory to
  process the image at this detail level" on a split heap before); the attempt on the heap
  keeps its own out-of-memory retry for the picture read.
- `ui/cyd/ui_kiosk.cpp`, `ui.cpp`, `ui.h`: `kioskPictureBuffer` makes the Picture screen's
  168 x 120 buffer again on the first 200 ms tick after the Wi-Fi goes off, before the card's
  buffers or a conversion can take its place (problem 2: the model's heap map showed the
  buffer made again inside the large block after other tasks' blocks had taken its place).
- `core/storage/library.cpp`: `loadImageInto` rests the memory card right after the screen's
  read (the card held about 20 KB for 3 s idle; on the board the free heap 5 s after the
  access point went off was 71,576 B, as with it on).
- `firmware/src/web_server.cpp`: the last status text (about 1.6 KB, swapped 4x/s while a
  browser is connected) is given back when the web server stops.
- Tests' heap model (`tests/unit/test_memory.cpp`, `tests/support/test_main.cpp`,
  `alloc_track.h`): the task runner takes the radio's frames while the access point is on
  (five 1,600 B blocks renewed; the first Lines at 74-78 KB idle went to 3.5-3.7 KB free on
  44e3399, the board 3,208-3,628); `apon`/`apoff` (16 KB kept from the first start, 37 KB
  given back, the Picture buffer given up and made again, the card read), `map`
  (`heapModelMap`), `SOT_MEMLAB_NOTES`, `SOT_MEMLAB_NORADIO`, `SOT_MEMLAB_CARDSTAYS`.
- Tried and dropped: laying the canvas and the picture into different blocks of a split
  arena (no change on the model).

## Tests

- `tests/unit/test_memory.cpp`:
  `memory_with_the_access_point_on_a_conversion_leaves_the_network_its_reserve` rewritten
  (lowest free >= 4 KB in every run that keeps the share at 64-96 KB idle; Tier 1 with >= 8 KB
  at 96 KB; Tier 3 at 80 KB; fails on 44e3399's app.cpp); new
  `memory_line_drawings_go_through_an_access_point_cycle` (Lines, AP on: Lines, Pattern, Lines,
  Crosshatch, AP off: Lines, Pattern, Lines at 86/90/94 KB idle: none fails, >= 4 KB with the
  AP on) and `memory_a_line_drawing_on_a_split_heap_is_made_at_the_reduced_width` (carved heap
  of blocks <= 17.4 KB: 112 px, noted; fails on 44e3399's app.cpp).
- `tests/simulator/test_simulator.cpp`: `sim_kiosk_picture_is_kept_and_read_only_while_the_heap_is_quiet`
  checks the 168 px buffer is there 600 ms after the Wi-Fi went off, before the picture is read.
- Host model (`docs/PERFORMANCE.md`, files `tmp/req017/scan-*.txt`, `s1-*.txt`,
  `m12-*.txt`, `map-head-91.txt`): lowest free during Lines with the AP on >= 5.3 KB at 64-96
  KB idle (44e3399 down to 1.3 KB); Wi-Fi-off rows identical to 44e3399; AP cycle: no
  conversion fails, the first Lines after AP off at Tier 1 from about 89-91 KB and 94-97 KB,
  Tier 3 or 4 below (sometimes 112 px). Problem 2 is reduced on the model, not removed.
- Private build of HEAD 44e3399 plus only this request's files (`tmp/req017/mb.sh`; the
  join work's uncommitted arena.*, line_route.*, planner.cpp, test_join_rule.cpp at HEAD):
  `sot_unit_tests` 241 of 241, `sot_integration_tests` 86 of 86, `sot_simulator_tests` 35 of
  35, `sot_image_regression` 4 of 4 (direct runs); `pio run -e cyd-i2c100` succeeds
  (firmware.bin 2,160,288 of 2,621,440 B).
- t2 through the orchestrator in the shared tree (`build/req017-debug`, which includes the
  join work's uncommitted files): PASS, every group (sot_unit 243, sot_integration 86,
  sot_simulator 35, image regression 4, browser 28, firmware build).

**Test-Run:** 20261206T042400-40471

## Regression impact and documentation

- Every device conversion with the access point on (line arenas 2 KB smaller, 8 KB when Tier 1
  would fit: Tier 3 instead of Tier 1 at about 80-88 KB idle on the model, Tier 4 instead of
  Tier 3 for some Lines at 72 KB, Tier 5 instead of 4 at 64 KB); Wi-Fi-off conversions
  unchanged on the model; a line drawing on a heap too split for its working width now
  converts at 112 px instead of failing; the Picture screen's buffer comes back 0.2 s after the
  Wi-Fi goes off (the thumbnail stays until the picture is read, 2 s); the card mounts and
  rests around each screen read. The desktop has no arena and no access point: none applies.
- Documentation: `docs/IMAGE_PROCESSING.md` section 3, `docs/KNOWN_LIMITATIONS.md`,
  `docs/PERFORMANCE.md` (host model figures, after the board run of 44e3399),
  `docs/BUILD_AND_TEST.md` (lab entries and switches), `docs/ux/KIOSK_UX_AUDIT_SPEC.md`
  section 6.1, ADR-000219 addendum.
- Board figures are not measured here: the coordinator flashes and runs
  `tmp/memtest/quick.py`, `upload.py`, `apmap.py` and the new `tmp/memtest/apcycle.py`
  (heap maps after the access point goes off).

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-DIAG-001 -> WORK-000110 -> VER-000115

## Transitions

- 2026-12-06T09:27:10.168220+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T09:31:00.275595+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
