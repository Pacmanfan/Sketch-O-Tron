# WORK-000085: Phase 2.2: malloc-inclusive host heap accounting

**Test-Run:** 20261205T150904-820611
**Status:** completed
**Type:** maintenance
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003
**Evidence:** VER-000087
**Test-Suites:** sot_unit

## Scope

Phase 2.2: malloc-inclusive host heap accounting

## Implementation

Audit §12 step 2.2 (finding F7): the host tests' heap accounting replaced
`operator new` only, so `GrayImage` pixels (`malloc`, `core/image/image.cpp`)
and stb_image's decode buffers (`malloc`/`realloc`) were invisible to the
memory tests; the densest-style test's 56 KiB cap left out the largest
blocks.

- `CMakeLists.txt`: `sot_test_support` links every test binary with
  `LINKER:--wrap=malloc,--wrap=free,--wrap=realloc,--wrap=calloc` and
  defines `SOT_TEST_WRAP_MALLOC=1` (not on Apple or MSVC, whose linkers have
  no `--wrap`; there it is 0 and only `operator new` is counted, as before).
- `tests/support/test_main.cpp`: `__wrap_malloc/free/realloc/calloc` route
  through the same tracker as `operator new/delete`, which allocates with
  `__real_malloc`, so nothing is counted twice. Same charge as before (size
  rounded to 8 plus 8 bytes, the device heap's), the same cap: beyond it
  `malloc` returns NULL (as the device does) and `operator new` throws.
  `realloc` charges only the difference and leaves the old block valid when
  refused; `calloc` checks the multiplication. The C and C++ runtime
  libraries' own allocations are not wrapped (shared libraries), which keeps
  their allocate/free pairs consistent.
- `tests/support/alloc_track.h`: documents the above; `heapCountsMalloc()`.
- No production code changed; the firmware is not affected (firmware.bin
  2,059,376 bytes before and after, the step does not touch `core/`,
  `ui/cyd/` or `firmware/`).

## Tests

- `memory_the_heap_accounting_counts_malloc_as_well_as_operator_new`
  (new): a `GrayImage` and `malloc`/`realloc`/`calloc` blocks are inside the
  measured peak; under a cap `GrayImage::create` fails and `realloc`
  returns NULL leaving the old block valid.
- `memory_every_style_at_its_densest_converts_within_the_device_heap`
  (caps from measurements now that the images are counted): 72 runs each at
  160 px and at 112 px (work memory 12 KiB). Measured worst **89,944 B at
  160 px, 58,272 B at 112 px** (halftone + connected; with operator new only
  the old cap was 56 KiB). Caps **90 KiB at 160 px** (lowMemoryThreshold
  110 KiB minus the 20 KiB `kHeapReserve` that `Application` keeps) and
  **64 KiB at 112 px** (about 87 KB free with the access point on, minus
  the same reserve); and the peak must include at least the two working
  images (tone and mask), so the test fails if the counting ever stops.
- `image_decode_memory_at_the_device_limits_is_counted_and_bounded` (new):
  the audit's §6.1 decode measurement as a test, eight files made in the
  test (grey PNG 160×114 and 160×160, RGB and RGBA PNG, JPEG q95 4:4:4 of a
  grey and of a colour picture, colour JPEG q75 4:2:0, paletted BMP) with
  `ResourceLimits::embedded()`; each peak at least the decoded picture and
  below its bound (measured + 13–16 %). Measured: 36,944 / 51,704 /
  154,744 / 206,264 / 121,240 / 121,240 / 82,840 / 102,416 B; the audit's
  harness had 36,914 / 51,680 / 154,720 / 206,240 B for the PNGs.
  (A progressive JPEG cannot be written by stb_image_write; step 2.3 adds
  one.)
- Every host binary was run with the wrapping before the t2 run:
  sot_unit 180 PASS, sot_integration 73 PASS, sot_image_regression 4 PASS,
  sot_simulator 31 of 32 with `sim_kiosk_tapping_the_picture_cycles_the_looks`
  FAIL, then failed 2 of 3 re-runs alone: the known pre-existing FLAKY rapid-tap check
  (VER-000042: 4 of 10 on an older parent; VER-000083).

## Regression impact and documentation

- Test infrastructure only. Any test that allocates with `malloc` under a
  `HeapBudget` is now charged for it; only `tests/unit/test_memory.cpp` and
  the new decode test use a budget. A pointer freed with `free()` that a
  shared C library allocated internally (`strdup`, `realpath(NULL)`,
  `getline`) would now be mismatched; none is used by `core/`,
  `simulator/`, `tests/` or `ui/cyd/` (searched).
- Documentation: `docs/BUILD_AND_TEST.md` (memory checks paragraph),
  `docs/PERFORMANCE.md` ("What a decode and a conversion need", host),
  SOT-STO-003 amended (the accounting, the caps) with the two new tests in
  its verified-by column.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003 -> WORK-000085 -> evidence VER-000087 -> tests/support/test_main.cpp, tests/support/alloc_track.h, CMakeLists.txt, tests/unit/test_memory.cpp, tests/unit/test_image.cpp

## Transitions

- 2026-12-05T20:08:44.726930+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-05T20:10:33.411289+00:00 active -> completed by agent-dev-20261205143528-44238c: Step 2.2 delivered: malloc, calloc and realloc counted by the host heap accounting; densest-style caps from measurements with the images included; decode memory test; gate PASS on run 20261205T150904-820611.
