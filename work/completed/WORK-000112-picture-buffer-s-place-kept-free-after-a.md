# WORK-000112: Picture buffer's place kept free after an access point cycle: no per-conversion heap strings, the main loop's exception record at start-up, failed allocations named

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Decision:** ADR-000219
**Evidence:** VER-000118

## Scope

Picture buffer's place kept free after an access point cycle: no per-conversion heap strings, the main loop's exception record at start-up, failed allocations named

## Implementation

The board's run of e694f8e (env cyd-i2c100, `tmp/memtest/{quick,upload,apmap,apcycle,xhatch}-e694f8e.log`):
with the Wi-Fi off every look fine (free 106,840, largest 61,428 after each, no failed
allocation). Open: (1) during Lines with the access point on the heap went down to
3,760-4,532 B free (the model said 5.3 KB or more), with 3 failed allocations, the last
5,632 B; (2) after conversions with the access point on, switching it off left the largest
block at 29,684 B and the next Lines read its picture at 129 x 86 px. The apcycle heap map
named problem 2's blocks in the Picture screen's place (free 20,480 at 3ffebb98 while the
access point is on): the conversion's note (160 B), the path's scratch file name (44 B), the
job header's coordinate system (60 B) and a 24 B block {1, 0x3ffbd91c, 0}.

- The 24 B block identified: ESP-IDF's `value_entry_t {key, value, next}` of
  `pthread_setspecific` (`pthread_local_storage.c`), key 1 = the C++ library's exception
  globals key (the toolchain's `libstdc++.a` `eh_globals.o` calls `pthread_key_create`,
  `pthread_getspecific`, `pthread_setspecific` and `malloc`): made with a task's first
  exception and kept as long as the task; on the main loop (which catches a lack of memory in
  the browser's requests and the console) it was made during the conversions with the access
  point on.
- `core/application/app.cpp`, `app.h`: the workspace's notes (`ws_.note`,
  `ws_.converted.note`) are buffers reserved in the constructor (320 / 192 B) and filled in
  place (`assign`, `+=`); `resetWorkspace()` and `clearConverted()` empty the workspace keeping
  them (all `ws_ = Workspace()` and `ws_.converted = Converted()`); `finishProcessing` copies the
  conversion's note into the reserved buffer instead of taking the conversion's string.
- `core/jobs/job.h`, `job.cpp`: `JobHeader::coordinates` is `const char*` set to
  `kJobCoordinateSystem` (a header is made per conversion); reading a job still refuses any
  other system. The format and its document are unchanged.
- `core/jobs/path_store.h`, `path_store.cpp`: the scratch file name is a 48-byte array in
  the store (`kScratchNameMax` 47; a longer name is refused with `InvalidArgument`).
- `firmware/src/main.cpp`: `std::uncaught_exceptions()` first in `setup()`, so the main
  loop's exception record is made at start-up.
- `firmware/src/esp_platform.cpp`, `.h`, `main.cpp`: the failed-allocation hook records the
  asking task's name and 8 return addresses; `heap` prints `last failed allocation in <task>
  at 0x...` (decode with addr2line against firmware.elf of the build), to answer whether a
  failure is the conversion's planned attempt (`sot-process`) or the radio's.
- Tests' heap model: per-conversion main-loop tag and "kept" count (`heapModelListTagged`,
  `SOT_MEMLAB_KEPT`), the bytes asked per block in `map:<bytes>`, `SOT_MEMLAB_NOOTHERS`,
  `SOT_MEMLAB_PICTURE`, the lab's note copies reserved before the model starts.
- Problem 1 analysed, not changed: with the board's 3:2 picture (`SOT_MEMLAB_PICTURE=160x106`)
  the model goes lower than the board (0.9 KB at 92-94 KB idle, the first attempt failing,
  made again without the network's share, radio frames refused): the edge mask (14,628 B at
  Tier 4) exceeds the tier's measured needs and is taken from the heap beside the arena.
  `kRadioHeapKeep` not raised (the stages size their work memory from the free heap).
  Recorded as open (PERFORMANCE, KNOWN_LIMITATIONS, ADR-000219 addendum).

## Tests

- `memory_line_drawings_go_through_an_access_point_cycle`: also checks that no conversion
  keeps a block on the main loop (`keptBlocks == 0`); against e694f8e's application the check
  fails with 2-4 blocks per conversion (run on the mirror build with HEAD's core files).
- `pathstore_keeps_its_scratch_name_in_the_store` (47-character name used, moved with the
  store, a longer one refused, `begin()` again starts afresh), `job_header_coordinate_system_is_the_constant`.
- Lab (model, not a test): with `SOT_MEMLAB_NOOTHERS=1`, after Lines/Pattern/Lines/Crosshatch
  with the access point on the Picture place reads free 20,480 at 86/91/94 KB idle and the
  buffer is made in it again at `apoff` (HEAD's application: 19,992/19,208/16,012).
- Mirror build (HEAD + this request's files): sot_unit_tests 245/245, sot_integration_tests
  88/88, sot_simulator_tests 35/35, sot_image_regression 4/4. `pio run -e cyd-i2c100`: SUCCESS
  (RAM 81,884 B, flash 2,094,810 B).

## Regression impact and documentation

- A workspace note longer than its reserved buffer still works (the string grows). A path
  store scratch name over 47 characters is refused (the application's is 17). The job file
  format is unchanged (`docs/DRAWING_JOB_FORMAT.md` untouched).
- Not covered: the UI's per-screen handler closures (12-byte closures on the ESP32 heap,
  remade at each rebuild) and other tasks' blocks could still land in the Picture place; none
  did on the board's map. Problem 1 is open.
- Docs: `docs/PERFORMANCE.md` (new section "After the board run of e694f8e, on the model"),
  `docs/KNOWN_LIMITATIONS.md`, `docs/BUILD_AND_TEST.md` (the `heap` line, the lab knobs),
  ADR-000219 addendum.

**Test-Run:** 20261206T054514-385668 (t2, PASS: sot_unit 245, sot_integration 88, sot_simulator 35,
sot_image_regression 4, sot_web 28, sot_firmware/build, audits)

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-DIAG-001 -> ADR-000219 -> WORK-000112 -> VER-000118

## Transitions

- 2026-12-06T10:44:57.791062+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T10:48:15.819639+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
