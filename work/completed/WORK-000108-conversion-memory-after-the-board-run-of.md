# WORK-000108: Conversion memory after the board run of 3d4bf56: phone uploads decoded in bands, the Picture screen's picture in the preview buffer, the line arena's keep and the least arena

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Decision:** ADR-000219
**Evidence:** VER-000113

## Scope

Conversion memory after the board run of 3d4bf56: phone uploads decoded in bands, the Picture screen's picture in the preview buffer, the line arena's keep and the least arena

## Implementation

The board's run of 3d4bf56 (`tmp/memtest/*-3d4bf56.log`): a phone upload with the access
point on refused with 507 (a failed allocation of 2,944 B); Lines failed after an access
point cycle (free 84,168, largest 21,492); the heap map showed a used 26,624-byte block at
3fff079c inside the 56,416-byte free block; the lowest free heap was 1,496 B during the
Celtic Knot's looks; Lines after Pattern or Crosshatch dropped to Tier 4 or read the picture
at 140 px.

- The 26,624-byte block was the touchscreen's Picture screen: it read the stored picture
  (25,600 B) on every rebuild, i.e. at every change of the application's state (a conversion's
  start and end, the Wi-Fi on and off), wherever the heap had room at that moment.
  `ui/cyd/ui_kiosk.cpp`, `ui.cpp`, `ui.h`: the picture is read a row at a time into the
  Style screen's 168 x 120 preview buffer, which the Picture, Style and Draw screens now
  share (one block that stays where it is); it is read, and the buffer made, only while the
  heap is quiet (`kioskPictureAllowed`: no conversion, Wi-Fi off, 2 s after either); while
  the Wi-Fi is on the buffer is given up; until the picture can be read its thumbnail stands
  in (made from the buffer, or the store's cached one; nothing is read from the store).
- `core/storage/library.*`: `loadImageInto` (a stored picture fitted into an existing canvas,
  a row at a time, checksum verified; `fitStoredFile` shared with `thumbnailOfFile`);
  `storeStagedRows`/`commitStaged`: with staging, a baseline JPEG that needs no reduction or
  turn goes from TJpgDec to `/tmp/import.gray` a band at a time, the thumbnail made from the
  same rows; `makeThumbnail` writes into the thumbnail directly (the 2,944-byte intermediate
  copy was the board's failed allocation); `cachedThumb`.
- `core/image/decode.*`: `decodeImageRows`, `GrayRowSink` (TJpgDec's bands handed over).
  `core/image/image.*`: `RowResizer` (`resizeImage` a source row at a time, the same pixels).
- `core/application/app.*`: the picture read for framing goes to the arena or a heap block
  only while the heap keeps `kFrameHeapKeep` (8 KB) beside the network's share, else it is
  read smaller (the old `sourceRoomBesideCanvas` removed); the canvas's room is held at the
  arena's low end while the picture is read at its high end; a line drawing's arena leaves
  `kOthersHeapKeep` (3 KB) more with the Wi-Fi off (the network's share with it on); the least
  arena 20 KB (was 24 KB; a 23 or 22.5 KB class block lends 23,544 or 22,520 B and was
  refused); `canvasBytesFor` uses the line drawing's detail.
- Tests' heap model (`tests/support/test_main.cpp`, `alloc_track.h`): TLSF class rounding of
  the block handed out (as the board: 25,600 -> 26,624), the largest block reported as the
  largest request that succeeds (as `multi_heap_get_info`), `heapModelCarve`.

## Tests

- `tests/unit/test_image.cpp`: `image_baseline_jpeg_is_decoded_in_bands_with_the_whole_decodes_pixels`
  (identical pixels, bands of 8 or 16 rows, peak <= 5 KB + 16 rows + 1 KB, refusals, a sink's
  error ends the decode); `image_row_resizer_gives_the_pixels_of_resize_image`.
- `tests/unit/test_storage.cpp`: `storage_a_staged_import_stores_what_a_direct_one_does`
  (two JPEGs and a PNG: picture, thumbnail, original identical; nothing staged left; a
  truncated JPEG leaves nothing); `storage_a_stored_picture_is_read_into_a_canvas_a_row_at_a_time`
  (copied, reduced, fill, checksum, at most 6,008 B held).
- `tests/simulator/test_simulator.cpp`: `sim_kiosk_picture_is_kept_and_read_only_while_the_heap_is_quiet`
  (the buffer stays across rebuilds, a conversion and Style and back; given up with the
  Wi-Fi on; another picture read only once the heap is quiet).
- `tests/unit/test_memory.cpp`: `memory_lab_runs_a_given_sequence_on_the_model`
  (`SOT_MEMLAB_ORDER`, `split:`/`carve:`/`unsplit`); the phone import test traces the import.
- Host model, twelve looks in a row at 56 to 88 KB idle, access point off and on
  (`docs/PERFORMANCE.md`): every conversion succeeds except the twelfth at 56 KB with the
  access point on (largest block 18,424); lowest free >= 5,052 B; Lines Tier 1 from 80 KB
  (Wi-Fi off), Tier 3 or better from 72 KB with it on. The board's carved heap after an access
  point cycle: Lines, Pattern, Lines, Crosshatch, Lines all succeed (3d4bf56 failed there).
- Private build of HEAD (214c9e0) plus this change (`tmp/req017/mb.sh`): `sot_unit_tests` 239
  of 239, `sot_simulator_tests` 35 of 35, `sot_integration_tests` 86 of 86,
  `sot_image_regression` 4 of 4, browser e2e all checks passed (direct runs).
- Firmware: `pio run -e cyd-i2c100` succeeds (RAM 81,724 B, flash 2,088,226 of 2,621,440 B).
- t2 through the orchestrator on the request's tree (`build/req017-debug`, the shared working
  tree with 214c9e0 committed): PASS, every group (sot_unit 239, sot_integration 86,
  sot_simulator 35, image regression 4, browser 28, firmware build `cyd`).

**Test-Run:** 20261206T025328-3862445
**Test-Run:** 20261206T042400-40471 (t2 of the code committed with WORK-000110, which includes this work; PASS)

Gate (`evidence/gates/WORK-000108.json`): FAIL on one check only, "the request's code changed
after test run": the claim of REQ-017 also lists `core/drawing/line_route.cpp`, `planner.cpp`
and `tests/unit/test_join_rule.cpp` (handed to the join work earlier), which another request
(REQ-CRASH-20261206-001) is editing in the shared tree since 02:54-02:57, during and after
this run. BLOCKED / ENVIRONMENTAL; none of this request's own files changed after the run,
and those three files are not part of this commit. The work stays active: REQ-017 is not
completed before the board's figures are in.

## Regression impact and documentation

- The kiosk's Picture screen (the picture shown at 105 % from the 168 x 120 buffer, the
  thumbnail for up to 2 s after a conversion or a Wi-Fi change and while the Wi-Fi is on);
  phone uploads with a card (band import); every device conversion (the picture read for
  framing, the line arena 3 KB smaller with the Wi-Fi off, arenas from 20 KB). The desktop has
  no arena and no staging: only the Picture screen's change and `canvasBytesFor` apply there.
- Documentation: `docs/IMAGE_PROCESSING.md` section 3, `docs/API.md` (uploads),
  `docs/KNOWN_LIMITATIONS.md`, `docs/PERFORMANCE.md` (host model figures),
  `docs/BUILD_AND_TEST.md` (the model's lab switches and its class rounding),
  `docs/ux/KIOSK_UX_AUDIT_SPEC.md` (section 6.1, preview memory), ADR-000219 addendum.
- Board figures are not measured: the coordinator flashes and reruns the six scripts.

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-DIAG-001 -> WORK-000108 -> evidence (pending)

## Transitions

- 2026-12-06T07:52:52.144298+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T09:31:02.564467+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
