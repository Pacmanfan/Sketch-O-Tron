# WORK-000099: Conversion memory: one scratch arena for the large buffers, nothing kept that splits the heap between conversions

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003, SOT-IMG-007
**Evidence:** VER-000108

## Scope

Conversion memory: one scratch arena for the large buffers, nothing kept that splits the heap between conversions

**Decision:** ADR-000218

## Implementation

- `core/common/arena.*` (new): `ScratchArena` (up to four heap blocks, Low/High placement,
  lending, peak), `ScratchScope`, `scratchAllocate`, `ScratchVector`; a block is placed at the
  top of its free block (a spacer takes the bottom for a moment) so that the other tasks'
  allocations made during a conversion land below it.
- `core/application/app.*`: the arena taken per conversion by the processing task and given
  back at the end, sized to the conversion's need (`reserveScratchFor`); a working copy of the
  picture on the internal store (`prepareWorkingSource`); the converted images parked on the
  internal store (`parkConverted`, `convertedImage`), also for an SVG drawing; a second attempt
  without the arena; the picture read smaller when no block holds it (`readGrayFileWithin`); the
  access point stopped before the settings change when it is switched off; no reduced-width note
  for an SVG drawing.
- `core/application/pipeline.*`: the line budget counts the arena; the canvas parked while the
  route runs when the route needs its room.
- `core/drawing/line_drawing.*`, `line_route.cpp`, `core/image/bitset.*`, `image.*`: the line
  stages' arrays, bit images and images in the arena; `pathMemoryBytes` 0 on the device (the
  path doubled from 7,680 to 15,360 bytes and the owner's Celtic Knot failed).
- `core/drawing/planner.cpp`: the join routing gives itself up when its memory cannot be had.
- `core/jobs/path_store.cpp`: one reservation, no shrink when a file is set.
- `core/storage/library.*`: `openImage`, `imageFile`, `readGrayFileWithin`.
- `core/network/api.cpp`: previews read back through `convertedImage`; `image_width` from the
  parked size.
- `ui/cyd/ui_work.cpp`: the preview read through `convertedImage`.

## Tests

- `tests/support/test_main.cpp`, `alloc_track.h`: the device heap model (lowest free, a heap
  split into pieces).
- `tests/unit/test_memory.cpp`: the board's sequences on the model (any order of the looks,
  every profile, after a Wi-Fi cycle, an SVG drawing after a fresh boot), the arena's tests
  (several blocks among them).
- `tests/integration/test_app.cpp`: `app_device_conversion_keeps_nothing_large_in_memory_between_conversions`.
- Firmware: `pio run -e cyd` and `-e cyd-i2c100` succeed (RAM 81,684 B, flash 2,048,762 B).

**Test-Run:** 20261205T232235-2857388

## Regression impact and documentation

- Every device conversion: memory placement, the working copy and parked images on the
  internal store (18-36 KB written per conversion). Desktop and simulator: no arena
  (`scratchArenaBytes` 0), behaviour unchanged.
- Documentation: `docs/IMAGE_PROCESSING.md` (scratch arena, limits, join routing),
  `docs/KNOWN_LIMITATIONS.md`, `docs/PERFORMANCE.md` (host model figures), `docs/API.md`,
  requirement SOT-STO-003, ADR-000218.
- Board figures are not measured yet: the owner flashes and measures (steps in the commit).

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003, SOT-IMG-007 -> WORK-000099 -> evidence (pending)

## Transitions

- 2026-12-06T02:43:10.928532+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T04:24:18.682726+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
