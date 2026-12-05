# WORK-000088: Phase 2.3: decode budget, a picture is decoded only when it fits

**Test-Run:** 20261205T152546-873946
**Status:** completed
**Type:** maintenance
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003
**Evidence:** VER-000089
**Test-Suites:** sot_unit, sot_firmware

## Scope

Phase 2.3: decode budget, a picture is decoded only when it fits

## Implementation

Audit §12 step 2.3 (F1, F2; incidents H and I): stb_image allocated until it
failed, so a picture that could not be decoded with the heap that was free
(an RGB or RGBA PNG at 160×160, a progressive JPEG, a JPEG with the access
point on) drove the heap to exhaustion before it was refused.

- `core/image/decode.cpp`, `decode.h`: `estimateDecodeMemory(data, len)`
  replays stb_image 2.30's allocations and frees for the file from its header
  alone: PNG (IDAT buffer grown by doubling, zlib output guess and doubling
  for interlaced files with realloc counted as old + new, picture, interlace
  passes, filter workspace, palette expansion, conversion to the channels
  asked for, 16 → 8 bits), JPEG (decoder state `sizeof(stbi__jpeg)`, each
  component's MCU-padded samples, coefficients when progressive, line
  buffers, output), BMP (3 or 4 channels, then the reduction); then the grey
  picture beside stb's result and an EXIF quarter turn; 16 bytes of heap
  bookkeeping per block. Returns the peak and the largest block.
  `decodeImage` asks `ResourceLimits::heapNow` (when set) and refuses with
  `OutOfMemory` and the figures, before anything is allocated, when peak +
  `decodeReserveBytes` > free heap or the largest block > largest free block.
- The header is now probed with the reader of the format the signature
  names (`stbi__png_info`, `stbi__jpeg_info`, `stbi__bmp_info`):
  `stbi_info_from_memory` tries JPEG first and allocated the JPEG decoder's
  state (18,568 B on the host) for every PNG and BMP, twice per import
  (probe and decode).
- `core/image/image.h`, `image.cpp`: `ResourceLimits::heapNow`,
  `heapNowCtx`, `decodeReserveBytes` (8 KB in `embedded()`, 0 on a desktop).
- `firmware/src/main.cpp`: `heapNow` reads `heap_caps_get_free_size` and
  `heap_caps_get_largest_free_block` (`MALLOC_CAP_8BIT`). Every decode on
  the device goes through it (browser upload, touchscreen import, gallery
  pictures at start), because the library uses the platform's limits.
- `tests/support/alloc_track.h`, `test_main.cpp`: `heapLargestBlock()`.

firmware.bin (cyd-i2c100): 2,059,328 → **2,063,104 bytes** (+3,776),
558,336 bytes left; static RAM 82,740 bytes, unchanged.

## Tests

- `image_decode_memory_estimate_covers_what_the_decode_takes` (new): 22
  kinds of file at or near the device's limits (grey/RGB/RGBA/grey+alpha/
  1-bit/16-bit/palette/tRNS/interlaced PNGs written by the test, baseline
  JPEGs 4:4:4 and 4:2:0, a 48×32 progressive JPEG with EXIF orientation 6
  embedded as bytes (synthetic, made with Pillow, command in the test),
  8/24/32-bit BMPs): the estimate is never below the counted peak of the
  real decode and at most 0.7 % above it (bound in the test: +25 % + 1 KB);
  the largest block is exact. Unreadable headers give 0.
- `image_decode_is_refused_before_allocating_when_the_heap_is_short` (new):
  RGB PNG 160×160 (~155 KB) with a fake heap: just enough → decodes; a byte
  short of the reserve, a block too small, or 100 KB free / 90 KB largest →
  `OutOfMemory` naming the need, with **less than 1 KB allocated** (counted);
  heap unknown → decodes; a grey 160×114 PNG decodes with 100 KB free.
- Existing decode tests unchanged and passing (the header probe change).

## Regression impact and documentation

- Refusals happen only when `heapNow` is set (the device). A picture whose
  decode would have succeeded with less than 8 KB of heap left is now
  refused; the reserve is a `ResourceLimits` value to be confirmed on the
  board. The estimate on the device uses the device's `sizeof(stbi__jpeg)`.
- **Board measurement (main session):** with the access point on, upload a
  browser-reduced JPEG (expect success), then POST a 160×160 RGB PNG to
  `/api/v1/artworks` (expect `507 out_of_memory` "needs about 152 KB", the
  board staying up), and compare `heap` before and after.
- Documentation: `docs/IMAGE_PROCESSING.md` §3 (header probe, decode
  budget; also corrected "decoded to gray plus alpha": one byte per pixel
  unless the file has alpha, as SOT-STO-003 says), `docs/API.md` (POST
  /artworks 507), `docs/PERFORMANCE.md`, `docs/KNOWN_LIMITATIONS.md`,
  SOT-STO-003 with the two tests.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003 -> WORK-000088 -> VER-000089 -> core/image/decode.*, core/image/image.*, firmware/src/main.cpp

## Transitions

- 2026-12-05T20:25:18.620380+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-05T20:27:27.957818+00:00 active -> completed by agent-dev-20261205143528-44238c: Step 2.3 delivered: decode budget from the header, refusal before allocating on the device, header probe without the JPEG state; gate PASS on run 20261205T152546-873946.
