# WORK-000106: Conversion memory after the board run: nothing left in the arena's block, the network's share with the access point on, phone uploads decoded by TJpgDec and staged through the internal store

**Status:** active
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Decision:** ADR-000219
**Evidence:** VER-000111, VER-000116

## Scope

Conversion memory after the board run: nothing left in the arena's block, the network's share with the access point on, phone uploads decoded by TJpgDec and staged through the internal store

## Implementation

The board's run of ecdab20 (`tmp/memtest/after-ecdab20.log`, `looks3-ecdab20.log`,
`celtic-ecdab20.log`): the largest block fell from 57,332 to 38,900 after the first
conversion and stayed; the free heap went down to 2,564 B (Lines, access point on) and
4,784 B (Celtic Knot); F-1 Jet's Landscape failed for memory.

- `core/diagnostics/logger.*`: the log's entries in a text ring allocated once (80 bytes of
  text per entry, an entry allocates nothing; a long entry pushes out older ones). Log
  strings written during a conversion were left inside the arena's block.
- `core/application/app.*`: the line tiers' table made at start-up; a style's dots given
  back once the path is planned; the note handed over copied out of the arena's block;
  `kWifiHeapKeep` 8 KB with the access point on (arena smaller, not below 25 KB for Lines;
  work memory reserve 28 KB; its floor never takes the share), a conversion that runs out
  of memory with the share kept made again without it before the arena is given up; raster
  keep 28 KB settling for 24 KB; `canvasBytesFor`, `sourceRoomBesideCanvas` (the picture read
  smaller only when neither the arena nor the heap holds the canvas beside it); staging set
  on the library with the device's limits.
- `core/common/arena.*`: `twoLargestGaps`.
- `core/image/decode.cpp`, `third_party/tjpgd/` (new, TJpgDec R0.03 from LVGL 9.2.2, grey
  output branch restored), `CMakeLists.txt`, `platformio.ini`: baseline JPEG decoded by
  TJpgDec in a 5 KB work area; the JPEG frame header read without stb_image's 18 KB probe;
  the decode estimate for TJpgDec.
- `core/storage/library.*`: `setStaging`, `storeStaged`, `storeFiles` (the common part of
  `storeImage`): with the pictures on the card an import stages the picture and thumbnail on
  the internal store and releases them before the card is mounted.
- `ui/web/app.js`: a small device always gets a JPEG made in the page.
- `firmware/src/main.cpp`: console `heapmap` (large free blocks and the used blocks between
  them, with their first bytes, collected without allocating); `esp_platform.*`: the card's
  last mount reason in a fixed buffer.

## Tests

- `tests/unit/test_memory.cpp`: the model tags what the conversion's task allocates and
  checks it leaves nothing (`leftBlocks` 0 in the looks, Wi-Fi-cycle and every-profile
  tests); `memory_with_the_access_point_on_a_conversion_leaves_the_network_its_reserve`
  (80 and 64 KB, Lines/Pattern/Lines, off and on); `memory_a_phone_picture_is_imported_with_the_access_point_on`
  (staged ok at 52 and 48 KB, direct fails).
- `tests/unit/test_image.cpp`: `image_baseline_jpeg_is_decoded_in_a_small_work_area_as_stb_image_would`
  (4:4:4, 4:2:0, odd size, grey, 4:2:2, restart markers; against stb_image mean <= 1, worst
  <= 3; peak <= picture + 6 KB; progressive still decodes); JPEG decode bounds 34 KB.
- `tests/unit/test_common.cpp`: `logger_entries_allocate_nothing_and_long_ones_push_out_older_ones`.
- `tests/support/test_main.cpp`, `alloc_track.h`: model tags (`heapModelSetTag`,
  `heapModelTagged`), `SOT_MEMLAB_STACK`.
- Firmware: `pio run -e cyd-i2c100` succeeds (RAM 81,724 B, flash 2,059,814 B of 2,621,440).
- t2 on the shared working tree (`build/req017-debug`): every group passes except `sot_unit`
  (4 drawing / line route / SVG cases) and `sot_image_regression`, which fail on another
  request's join work in progress in the same tree (REQ-CHAT-20261206-001: `line_route.*`,
  `planner.*`, `pipeline.cpp`, `styles.cpp`, `tests/unit/test_join_rule.cpp`): BLOCKED /
  ENVIRONMENTAL, not this change. HEAD plus this change alone (private build of the
  request's files on HEAD, `tmp/req017/mb.sh`): `sot_unit_tests` 231 of 231,
  `sot_integration_tests` 86 of 86, `sot_image_regression` 4 of 4 (direct runs, not
  orchestrator records). The gate cannot pass until that work is in.

**Test-Run:** 20261206T010642-3355219
**Test-Run:** 20261206T042400-40471 (t2 of the code committed with WORK-000110, which includes this work; PASS)

Gate: still FAIL after the passing run and pass evidence VER-000116, on the committed
evidence VER-000111 alone (status BLOCKED; it links the environmental run
20261206T010642-3355219, which failed on another request's work in progress). Committed
evidence is not edited; the owner's waiver of 2026-12-05 names WORK-000094/095, not this
record, which stays active until the owner decides.

## Regression impact and documentation

- Every device conversion with the access point on (smaller arena, possibly a lower tier);
  every JPEG import (another decoder for baseline files); imports with a card (staged through
  the internal store, about 30 KB more written to the internal flash). Desktop: no staging,
  no network share (`scratchArenaBytes` 0); TJpgDec decodes baseline JPEGs there too.
- Documentation: `docs/IMAGE_PROCESSING.md` (sections 3 and 11), `docs/API.md` (uploads),
  `docs/KNOWN_LIMITATIONS.md`, `docs/PERFORMANCE.md` (host figures), `docs/BUILD_AND_TEST.md`
  (`heapmap`, lab switches), `docs/ARCHITECTURE.md` (third-party code), requirements
  SOT-STO-003 and SOT-DIAG-001, ADR-000219.
- Board figures are not measured: the coordinator flashes and runs `tmp/memtest/frag.py`
  (steps in the commit message).

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-DIAG-001 -> WORK-000106 -> evidence (pending)

## Resolution

Not completed through `scripts/work.py`: it requires a PASS gate record and has no waiver. REQ-CHAT-20261205-017 was completed with the owner's recorded gate waiver (2026-12-06):

> Owner waived the completion gate for this request; both decisions are recorded as follow-ups in the request. 2026-12-05 ("Waive all three"): WORK-000094 and WORK-000095, whose gates fail only on old linked t2 runs (20261205T172356-1223248, 20261205T173805-1317101, 20261205T181226-1440788, 20261205T181730-1482349) that failed on the README length and a racy panel test, both since fixed (a04ca89, f6e6d89). 2026-12-06 ("yes, waive should cover the WORK-000106"): WORK-000106, whose own code passes (VER-000116), while its gate fails on the old BLOCKED VER-000111 (run 20261206T010642-3355219, another request's work in progress in the shared tree). The request's other 12 work records completed with PASS gates. work.py has no waiver, so WORK-000094/095/106 stay active with this resolution noted in each.

## Transitions

- 2026-12-06T06:02:13.820340+00:00 created in active by agent-dev-20261205143522-fd5e1a
