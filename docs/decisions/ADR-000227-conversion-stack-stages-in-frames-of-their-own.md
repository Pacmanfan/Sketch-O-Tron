# ADR-000227: The conversion's stages keep frames of their own; the task's stack has a budget on the host and a floor on the board

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (conversion pipeline and path planning: stack use on the device)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-STO-003 (extended), SOT-DRAW-002 (unchanged)
**Request:** REQ-CHAT-20261206-009
**Amends:** ADR-000221 (the route's list of waiting parts: 24 entries, not 40)

## Context

A conversion runs on the task `sot-process`, whose stack is 12,288 bytes
(`firmware/src/esp_platform.h`). An overflow restarts the board
(REQ-CRASH-20261206-001, ADR-000221). The firmware prints after each
conversion how much of the stack was never used.

The coordinator measured on the board (ESP32-2432S028R, env `cyd-i2c100`):

| Firmware | Conversion | Stack never used |
|---|---|---|
| 88cbcf7 | Crosshatch, Pagoda (hatch angle 45, tone 50) | 1,732 |
| 097e104 | Pattern, Cat | 5,244 |
| 097e104 | Crosshatch, Cat (hatch angle 0, tone 60) | 1,888 |
| 097e104 | Crosshatch, Pagoda | 1,484 |

The host's stack probe had predicted that the new look values change the
stack by 16 to 48 bytes (`docs/audits/look-settings-evaluation.md` §5.2).
The board's figure moved by 248.

### The deepest chain

Frames are from the firmware's own build (`-fstack-usage`, and the `entry`
instruction of every function in the image: on Xtensa's windowed ABI that is
the whole frame). Which chain is deepest was found by running the same
conversions on the host with every call traced and weighted with the
device's frame of the same function (the method is in
`evidence/VER-000135/method.txt`).

In Crosshatch the hatch strokes are an unordered set. The planner joins them
with the route (SOT-DRAW-002), and the route writes the path from inside
itself. On the device the path goes to its scratch file from the first point
(`pathMemoryBytes` 0), so about every 2 KB of path `PathStore::add` calls the
file system from the bottom of that chain:

| Function | Frame before | Frame now |
|---|---|---|
| `Application::runProcessing` | 1,152 | 1,152 |
| `runConversionPipeline` | 1,440 | 224 |
| `planStage` (new) | – | 192 |
| `planPathTo` | 1,520 | 1,200 |
| `planPathTo`'s route of a stored set (`routeStored`) | 400 | 400 |
| `routeLineDrawing` (holds the `Router`) | 736 | 736 |
| `Router::routeTile` (holds the `TileRouter` and the waiting parts) | 1,376 | 1,248 |
| `TileRouter::route` | 624 | 624 |
| the walk's and the line writer's callbacks (eight frames) | 304 | 304 |
| `planPathTo`'s `addStroke` | 224 | 224 |
| `planPathTo`'s `emit` | 64 | 64 |
| `PathWriter::add` | 32 | 32 |
| `PathWriter::out` | 288 | 96 |
| `PathStore::add` | 240 | 112 |
| **the application's chain at the file-system call** | **8,400** | **6,608** |

Below `PathStore::add` the device goes through `ArduinoFileSystem`
(`writeFile` 160, `appendFile` 112), Arduino's file class, newlib's stdio,
the VFS, LittleFS, the partition and flash drivers. The host has none of
that. Two figures for it:

* **From the board:** the stack used less the chain above. Pagoda used
  10,804 bytes, so 2,404 lie outside the chain; Cat 10,400, so 2,000;
  Pattern on Cat 7,044 with a chain of 4,960, so 2,084; Pagoda at 88cbcf7
  10,556, so 2,156. About 200 of these bytes are not the file system but
  the task's own start: the coprocessor save area and the thread-local
  block at the top of its stack, and its entry frames above `runProcessing`
  (an estimate from the port's code; the block's size was not measured).
* **From the firmware's call graph:** at most 3,152 bytes below a write
  (`writeFile`; `appendFile` 3,120), 2,144 to 2,672 below a read. This is an
  upper estimate: indirect calls (the VFS table, LittleFS's callbacks, the
  flash driver's chip functions) were resolved by hand, and where several
  targets were possible the deepest was taken.

The second deepest chain needs no file system: the same chain to
`PathWriter::out`, then `DrawingTimeEstimator::window` (896, its 97 speeds as
`double`) and a libm call. It was 9,312 bytes before and is 7,648 now.

### Why the board's figure moved by 248 bytes

Not by the application's frames. Every function of the chain has the same
frame in the build of 88cbcf7 and in the build of 097e104 (`-fstack-usage` of
both, `evidence/VER-000135/frames-88cbcf7-097e104.txt`). The look values do
not change the chain either: traced with the old values (45, 50) and the new
ones (0, 60), Pagoda and Celtic Knot take the same chain to the byte, Cat 32
bytes more with the new ones.

So the 248 bytes are below the application or beside it:

* The deepest point is a file write, and a conversion makes few of them: one
  `writeFile` and then one `appendFile` for each 2 KB of path (Cat's
  Crosshatch path is 5 KB, Pagoda's 9 KB). The stack's high-water mark is
  whichever of those few writes went deepest.
* How deep a write goes depends on what LittleFS has to do for it: a plain
  commit to the directory's log, a commit that compacts it, one that splits
  it, a block allocation that scans the file system, a repair of an orphan.
  In the firmware's call graph those are 16 to 176 bytes apart, 432 between
  the shallowest and the deepest (2,688 to 3,120 below `appendFile`). Which
  one a write needs depends on the path's length and on what is on the
  store, and both differed between the two runs: other look values give
  another path, and the store held other files.
* An interrupt taken while the task is at its deepest puts its frame (192
  bytes) on the task's stack before the handler changes to the interrupt
  stack.

The same shows inside one firmware: Cat and Pagoda at 097e104 take the same
application chain (Cat 32 bytes more) and their figures are 404 bytes apart
the other way.

**This is located, not proven.** Which LittleFS branch or interrupt made up
the 248 bytes cannot be read from the board's one figure, and the board was
in use, so nothing was run on it for this request.

### How far the host probe is from the device

The probe that made the prediction
(`join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`)
runs `runConversionPipeline` without a path sink. It measures the chain to
the time estimator in x86-64 frames. It does not run `runProcessing`, the
path store or any file system. The device's deepest point is 2.0 to 2.4 KB
below anything it runs (by the board's figures; up to 3.2 KB by the call
graph), and that part is the one that varies. Its prediction was right for
what it measures: the application's chain moved by 0 to 32 bytes on the
device.

| Crosshatch, Pagoda | Before | Now |
|---|---|---|
| Host probe, Debug build (device's path, `stack_budget_…`) | 12,128 | 10,848 |
| Host probe, Release build | 11,048 | 8,896 |
| Device frames, application only (to the time estimator) | 9,312 | 7,648 |
| Device frames, application at the file-system call | 8,400 | 6,608 |
| … with the call graph's deepest write below it (estimate) | 11,552 | 9,760 |
| Board, stack used (12,288 less "never used") | 10,804 | 9,012 expected (estimate) |

## Decision

1. **The pipeline's stages are functions with frames of their own.**
   `runConversionPipeline` was one function. The compiler put the line
   drawing's stage and the SVG stage into it, so its frame (1,440 bytes) held
   every stage's locals and stayed under the planner for the whole plan
   stage. Now `frameStage`, `lineDrawingSet`, `vectorStrokes` and `planStage`
   are marked `SOT_NOINLINE` (`core/common/util.h`: `noinline` for GCC and
   Clang, nothing elsewhere), and the settings copy for the line drawing's
   framing is made where it is used. During planning 224 + 192 bytes are
   left.
2. **`planPathTo` keeps only what every set needs.** The ways a set is drawn
   (a stored set as written, a stored set in the greedy order with its two
   readers and its batch, a hand-made set through a store of its own, a
   generated set) are local functions with frames of their own. While the
   route runs, no reader of the store is open in `planPathTo`: before, one
   was opened and not used. The messages of refusals are built in functions
   of their own, in `planner.cpp` and in `path_store.cpp`, so their strings
   are not in the frames of `PathWriter::out` and `PathStore::add`.
3. **The route's list of waiting parts is 24 entries, not 40** (amends
   ADR-000221, decision 1). 24 entries hold 23 halvings one inside another:
   a part of eight million strokes down to single ones. A tile holds at most
   as many strokes as its memory allows, some thousands on the device.
4. **The stack is not made larger.** 12 KB must be free in one block for
   every conversion, and with the access point on the heap goes down to 14
   to 15 KB free during one.
5. **A budget on the host.** `stack_budget_a_conversion_task_stays_within_its_stack_budget_in_every_look`
   (`tests/unit/test_stack_budget.cpp`) runs the task's whole entry
   (`Application`, the device's limits, the arena, the path in its scratch
   file) on a painted stack and fails above 11,392 bytes in a Debug build
   and 9,752 in a Release build: Crosshatch's figure over the whole gallery
   plus 512. Lines and Pattern are held to the same budget.
6. **A floor on the board.** After a firmware change under `core/` or in the
   platform's file system, the board's line `sot-process: stack never used`
   is read for Crosshatch. **2,048 bytes or more is safe**:
   * 950 bytes: the call graph's deepest write (3,152, and about 200 for the
     task's own start) is that much deeper than the deepest the board has
     shown (2,404);
   * 400 bytes: two interrupt frames, one taken inside the entry of another;
   * 700 bytes left for what a later toolchain, SDK configuration or LittleFS
     version adds to frames that are not ours.

   A figure under 2,048 is not an overflow, but it is a reason to look before
   more is added to the chain.

## Consequences

* The application's chain at its deepest file-system call is 1,792 bytes
  shorter in Crosshatch (and in an uploaded SVG's own lines, which take the
  same route), 1,616 in Pattern, 64 in a photograph's line drawing (its
  deepest point is the line route's own store, not the planner).
* Expected on the board (estimates, from the measured figures plus the
  frames taken off): Crosshatch 3,276 on Pagoda and 3,680 on Cat, Pattern
  6,860 on Cat. A single figure can be some hundred bytes off either way,
  as the figures before were. With the call graph's deepest write, the
  task's own start and one interrupt frame the stack would hold about
  10,150 bytes: about 2,140 would be left.
* No output changes. The image-regression references are the same byte for
  byte, and the sixteen line drawings of REQ-CHAT-20261206-006 measure the
  same with and without this change.
* Firmware: 556 bytes more flash, static RAM unchanged.
* `SOT_NOINLINE` costs a call where the compiler would have inlined: four
  calls a conversion and one a set.
* Not done, and what it would give: `runProcessing`'s `PipelineInput` and
  `PipelineOutput` (about 870 bytes of its 1,152) could move to the heap for
  the conversion. That takes the same bytes from the heap while it is at its
  lowest, so it is kept for the case that the board shows less than the
  floor.
* Not covered by the budget: the file system below the application, and
  recursion that the tile's size bounds (`std::sort` in the tile router: 64
  bytes a level on the device, at most 2·log2 of a tile's ends).

## Alternatives considered

* **A larger stack.** Rejected: see decision 4.
* **The route's and the planner's large objects on the heap or in the
  arena** (`TileRouter`, about 600 bytes; `PathWriter` with the time
  estimator's window, about 500). Rejected for now: the route runs when the
  heap is at its lowest, and the arena's room is the route's work memory.
* **A smaller window in the time estimator** (`double v[97]`, 896 bytes).
  Rejected: it changes the estimates, and that chain is not the deepest.
* **Writing the path from a shallower frame.** The route emits the whole
  path from inside itself; to write it elsewhere it would have to be held,
  which the device cannot.
* **A check of the device's frames in the test tiers** (build the firmware
  with `-fstack-usage` and add up the chain). Not added: the firmware build
  is not part of the CMake build, and the chain's functions change names
  with the code. The method is recorded with the evidence for the next time
  the figure is questioned.
