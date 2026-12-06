# WORK-000113: Heap beside a conversion after the board run of f2023eb: 512-byte file buffers, GET /workspace as text, the Picture place listed block by block, the phone upload in the model

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Decision:** ADR-000219
**Evidence:** VER-000119

## Scope

Heap beside a conversion after the board run of f2023eb: 512-byte file buffers, GET /workspace as text, the Picture place listed block by block, the phone upload in the model

## Implementation

The board's run of f2023eb (env cyd-i2c100, `tmp/memtest/{xhatch,quick,upload,apmap,apcycle}-f2023eb.log`):
problem 2 fixed in the plain access point cycle (the Picture place free 20,480 at 3ffebe7c after
Lines/Pattern/Lines with the AP on, largest 55,284 from 6 s after AP off, the next Lines at full
size). Open: (a) the phone flow: after the upload with the AP on about 1 KB of blocks at each end of
the place (free 18,504 at 3ffec280), largest 31,732 after its Lines and AP off; (b) lowest free
during AP-on Lines 2,476 (apcycle) / 3,504 (quick) / 5,164 (upload); (c) the failed allocations
decoded by the coordinator: sot-process 4,096 B = newlib `__smakebuf_r` from `fopen("a")`'s seek;
loopTask 5,632 B = `Json::set` in `ConversionSettings::toJson()` (GET /workspace's tree).

- `firmware/src/esp_platform.cpp`: every file opened by `ArduinoFileSystem` (LittleFS and the
  card) gets `setBufferSize(512)` before its first operation (`readFile`, `writeFile`,
  `appendFile`, `openRead`); `appendFile` opens with "r+" and seeks to the end, because
  `fopen("a")` seeks inside fopen and makes the 4 KB buffer before it could be set.
- `core/network/api.cpp`, `api.h`: `Api::workspaceText()` writes GET /workspace (and the
  convert/settings replies that return the ws doc) as text with `JsonWriter`, the settings
  through `ConversionSettings::appendJson`; reserved at once (1,280 B + note + error message).
  `workspaceJson()` removed. `core/common/json.h`: `JsonWriter::valueText()` (where a value
  already written as JSON text is appended).
- `firmware/src/main.cpp`: `heapmap <hex address> <bytes>` lists every block, free or used,
  that starts in the range, one by one (at most 72), with its first bytes.
- `tmp/memtest/apcycle.py` (not committed; the coordinator's board script): finds the place
  (the free block of 20,000-21,000 B in the AP-on map), uploads `phone-160x114.jpg` over
  Wi-Fi (nmcli rescan, `frag.wifi_upload`), Lines of it with the AP on, the F-1 Jet looks, AP
  off, Lines of both, and lists the place block by block with every map; deletes the upload.
- Tests' heap model: an `upload` lab step (a 160 x 114 JPEG through `Api::handle` POST
  /artworks with the body in another task's block, the main loop's part tagged and counted)
  and `pick:upload` / `pick:start`. With it the upload keeps no main-loop block at 86/91/94
  KB idle: the board's blocks in the place are not the application's part of the upload.

## Tests

- `api_workspace_text_is_the_workspace_tree_byte_for_byte` (integration): GET /workspace equals
  the former tree's dump at start, selected (a name with quotes), custom settings, converted,
  with a path, with a saved job; one GET /workspace with a path costs 1,328 B at the heap's peak
  against 14,808 for the tree (host, 1,142 characters).
- `memory_a_phone_upload_keeps_no_block_on_the_main_loop` (unit, model): AP on, upload, Lines of
  it, AP off, Lines; every step ok, nothing left by the task, nothing kept on the main loop, at
  86 and 94 KB idle.
- Not testable on the host: the firmware's file buffers and `heapmap` range (firmware only);
  `pio run -e cyd-i2c100` SUCCESS (RAM 81,884 B, flash 2,091,978 B).
- Mirror build (HEAD + this request's files): sot_unit_tests 246/246, sot_integration_tests
  89/89, sot_simulator_tests 35/35, sot_image_regression 4/4.

## Regression impact and documentation

- File reads and writes on the device go through a 512-byte C library buffer instead of 4 KB:
  more, smaller calls into LittleFS / FAT for byte-wise readers (the path playback reads
  through `IReadStream`); appends use "r+" plus a seek to the end (one writer per file).
- GET /workspace's bytes are unchanged (the test compares them with the tree's); docs/API.md
  needs no change.
- Docs: `docs/PERFORMANCE.md` ("After the board run of f2023eb"), `docs/KNOWN_LIMITATIONS.md`,
  `docs/BUILD_AND_TEST.md` (`heapmap <address> <bytes>`, the `upload`/`pick:` lab steps),
  ADR-000219 addendum.
- Open: the phone upload's blocks in the place (to be named on the board with the new
  listing); the 3:2 picture's edge mask beyond the tier's needs (previous round).

**Test-Run:** 20261206T061731-520928 (t2, PASS: sot_unit 246, sot_integration 89, sot_simulator 35,
sot_image_regression 4, sot_web 28, sot_firmware/build, audits)

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-DIAG-001 -> ADR-000219 -> WORK-000113 -> VER-000119

## Transitions

- 2026-12-06T11:17:21.263576+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T11:20:01.092089+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
