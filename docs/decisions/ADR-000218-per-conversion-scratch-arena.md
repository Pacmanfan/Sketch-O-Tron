# ADR-000218: One scratch arena per conversion on the device, nothing large kept between conversions, and only three looks

**Status:** ACCEPTED
**Date:** 2026-12-05
**Type:** architecture (memory use, image processing, looks)
**Requirements:** SOT-STO-003, SOT-UI-012, SOT-CFG-001, SOT-GAL-006.
**Request:** REQ-CHAT-20261205-017. **Work:** WORK-000099, WORK-000100.

## Context

The ESP32 has about 80 KB of free heap with Wi-Fi off (board, firmware 4c69a81:
console idle 82,768 B, largest block 63,476 B). The board showed:
* Lines reached Tier 1 only on some pictures after a reset, and Tier 3 after other
  conversions or after the access point had been on and off (85,744 B free, but no
  block over 26,612 B);
* 2 of 11 profiles refused "Not enough memory to load the image" in a sequence;
* the memory card's mount needs one block of 22,792 B (four file buffers), so any
  large block held while idle stops the gallery and the card pictures;
* the owner's Celtic Knot (an SVG drawing) failed: the path, kept in memory up to
  8 KB in a string, doubled from 7,680 to 15,360 bytes (last failed allocation
  15,361 B).

On a model of the device heap (`tests/support/test_main.cpp`: ESP-IDF's TLSF with
16 second-level classes, the board's five DRAM regions, a 12 KB processing stack and
the other tasks' allocations calibrated to the board's drift), what held and split
the heap between conversions was: the converted images (canvas and mask) kept in
the workspace; the path's in-memory buffer; small blocks of the other tasks that
land just after a large block allocated at the bottom of the largest free block,
and stay there when it is freed.

## Decision

1. **Per-conversion arena.** The processing task, once its stack exists, takes a
   scratch arena (`core/common/arena.*`) and gives it back when the conversion
   ends. Its size is what the conversion needs: for Lines the picture with the
   canvas, the canvas with the line stages' Tier 1 memory, and the route's
   (about 50 KB at 160 px); for Pattern and Crosshatch the picture with the canvas
   and the canvas with the mask, at 160 px when the heap keeps 24 KB beside it,
   else at 112 px. The heap keeps 14 KB beside it for Lines. Images (`GrayImage`,
   `BitImage`) and the line stages' arrays are placed in it through a thread-local
   scope; whatever does not fit uses the heap.
2. **Several blocks when the heap is split.** The arena is made of up to four heap
   blocks, the largest first; each allocation is placed within one. A block is
   placed at the top of its free block (a spacer takes the bottom for a moment)
   when 8 KB of heap stay free meanwhile, so that what other tasks allocate during
   the conversion lands below it and the free block is whole again afterwards.
3. **Nothing large between conversions.** The picture is read from a working copy
   on the internal store (made once per picture; a conversion never mounts the
   card). At the end the canvas and mask are written to the internal store
   (`/tmp/work-tone.gray`, `/tmp/work-mask.gray`) and read back for a preview
   (`Application::convertedImage`); the path goes to its scratch file from the
   first point through a 2 KB buffer (`pathMemoryBytes` 0). An SVG drawing's
   images are parked the same way.
4. **Fallbacks, never a failure for memory.** When no free block holds the whole
   picture, it is read smaller to fit the largest (`readGrayFileWithin`, noted).
   When the arena attempt runs out of memory, the conversion runs once more
   without it at the reduced width. The planner's join routing gives itself up
   when its memory cannot be had and joins straight.
5. **Three looks.** The Style screen and the gallery offer Lines (default),
   Pattern and Crosshatch. The other algorithms stay for the full mode's profiles
   (one implementation, SOT-UI-009; they take about 14 KB of flash and no static
   RAM). Artwork metadata format 2: a picture saved by format 1 with a retired
   look opens on Lines.

## Consequences

* Host model, board-calibrated (`memory_*` tests, `SOT_MEMLAB=1`): Lines at Tier 1
  every time, in any order with the other looks and after every profile, and after
  a Wi-Fi cycle (pieces of 26,612 B); the least free heap during Tier 1 Lines
  9.7–11.6 KB (the board showed 4.8–7.7 KB without the arena); the largest block
  after a sequence 57–59 KB instead of 45 KB; the card mounts after every
  conversion. Board figures replace these when measured.
* Pattern and Crosshatch run at 112 px on an idle heap of about 80 KB (160 px
  needs a 44 KB arena and about 15 KB beside it) and at 160 px with more free.
* Each device conversion writes 18–36 KB to the internal store (the parked images).
* The arena's lock is a short spin: users are the processing task and the main
  loop, on different cores or at equal priority.

## Rejected

* An arena held from boot: it stopped the card's mount (one block of 22,792 B).
* Taking all free memory minus a reserve for the arena: the least free heap fell to
  about 5 KB and the next allocation of another task split the block.
* Removing the retired algorithms: 14 KB of flash, and the full mode would lose
  profiles.
