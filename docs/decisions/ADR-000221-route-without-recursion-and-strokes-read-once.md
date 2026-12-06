# ADR-000221: The route halves a part in a loop, not by recursion; it reads each stroke about once; it routes in smaller parts down to the least work memory instead of refusing

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (path planning: the line route's memory, stack and reads)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-DRAW-002, SOT-STO-003 (extended)
**Request:** REQ-CRASH-20261206-001
**Amends:** ADR-000220 (how the route splits a tile that does not fit)

## Context

The board ran 214c9e0 (ADR-000220, env cyd-i2c100):

* **Crash.** Crosshatch rebooted the board on Pagoda and on Cat: "Stack
  canary watchpoint triggered (sot-process)" in the plan stage
  (`tmp/memtest/crash-214c9e0.log`). The decoded chain was
  `runProcessing` → `runConversionPipeline` → `planPathTo` →
  `routeLineDrawing` → `routeTile` → `routePart` (calling itself three times)
  → `TileRouter::route` → the line writer → `routeSet`'s callback →
  `PathWriter` → `DrawingTimeEstimator::window`. The conversion task's stack
  is 12,288 bytes. From the firmware's `-fstack-usage` the frames along that
  chain added up to about 12.4 KB: `routePart` was 880 bytes a level,
  `window` 1,664, `planPathTo` 1,520, `runConversionPipeline` 1,440,
  `runProcessing` 1,136. A part that did not fit the route's memory was
  halved by `routePart` calling itself on each half, so the depth grew with
  how short memory was.
* **Refusal.** Celtic Knot in Crosshatch was refused ("cannot be joined …
  in the memory free now") at idle memory. The halving sorted the part's
  strokes with 8-byte keys, one per stroke, taken from the route's budget.
  When memory was short those keys did not fit either, and the part was
  refused.
* **Time.** Lines conversion on the board (Wi-Fi off, first conversion)
  rose from 30 to 77 s on Pagoda (68 to 124 s Celtic Knot, 29 to 40 s Cat,
  18 to 24 s F-1 Jet). On the device the stroke store spills to a scratch
  file on the memory card, so each `loadAt` is a seek and a read. The
  strict route's contact sweep reads each stroke beside each of its
  neighbours. On the host, Pagoda's route made about 49,500 store reads at
  Tier 2, against about 5,500 before ADR-000220.

## Decision

1. **No recursion in the route.** `Router::routePart` keeps the parts it
   still has to route in a fixed list on its frame (`Range todo[40]`) and
   loops. Each pass takes the last part. If the part does not fit, the
   loop pushes its two halves, second half first, so the first half is
   routed next and each half starts from where the line stands, as before.
   A halving is the median of the part's strokes ordered along the longer
   side of their ends' midpoints' box, which is the order of before, so
   the halves are the halves of before. The list never holds more
   than log2(n) + 1 parts. The conversion's stack no longer depends on the
   picture or on the memory.
2. **Halving without memory or reads.** When a stroke is gathered into a
   tile, the route notes its ends' midpoint (`gatheredMid_`, two 16-bit
   values in 1/16 pixel). `Router::halve` orders the part with an in-place
   heap sort of the stroke offsets and midpoints, keyed by (midpoint,
   offset). It allocates nothing and reads nothing from the store.
3. **Fewer failed attempts.** An attempt that runs out of memory has
   already read its strokes. The route remembers the fewest strokes of a
   part that did not fit (`tooMany_`). A later part at least one and a half
   times that size is halved without being tried. Parts of the same size
   are still tried: their needs differ, and every extra part is another
   bridge. Halving parts that are only as large added 8 % of blank paper
   at Tier 5 on the host. At one and a half times, Tier 1 is unchanged and
   Tier 5 has 5 % more.
4. **Strokes read about once.** Each tile has a `StrokeCache`: a ring of
   the tile's points as the store gives them (1/8 pixel in 16 bits, checked
   to round-trip exactly), indexed by the stroke's place in the tile, with
   the oldest stroke evicted first. The cache uses only memory the tile is
   not using:
   * at most a quarter of the route's free budget, and at most 8 KB;
   * allocated only in the thread's scratch arena, at the end opposite the
     scope's (`scratchAllocateInArena(n, true)`), never from the heap, so
     it leaves no hole among the route's blocks;
   * when the budget or the arena is short (`Budget::onShort`,
     `Buf::alloc`), it gives half of itself back, or all of itself when
     small. It never stops a tile from fitting.

   Without an arena (host tools) there is no cache. The route's output is
   the same with or without it.
5. **Tiles sized to the memory in the planner.** `routeSet` (Crosshatch's
   hatching, Pattern's sets, SVG shapes the planner orders) sets the route's
   tile cap to the memory divided by 64. That is 384 ends in 24 KB and 96
   in 6 KB, as the line drawing's tiers do, so few tiles have to be halved.
6. **Smaller frames.** `DrawingTimeEstimator::window` works out each
   segment's length again when it needs it instead of keeping an array of
   them (1,664 to 896 bytes on the device, same figures).

## Consequences

* **Device frames** (xtensa, `-fstack-usage`, cyd-i2c100):
  * `routeTile` is 1,360 bytes and includes the iterative `routePart` and
    its list;
  * `routeLineDrawing` 736, `TileRouter::route` 624, `window` 896;
  * the old chain's three `routePart` levels (2,640 bytes) are gone, and
    no frame repeats.

  The frames along the crash chain now add up to about 9 KB of the 12,288.
  The firmware prints the measured figure after each conversion
  ("sot-process: stack never used X of 12288").
* **Host stack** (`join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`):
  * Crosshatch uses 11.9 KB in the Debug build and 12.0 KB in the Release
    build, the same at 24, 13 and 6 KB of work memory;
  * before the change it used 13.9 KB at 24 KB and 16.9 KB at 13 KB (Debug);
  * Lines uses 9.6 KB, Pattern 5.2 KB.
* **Refusals.** Pagoda, Cat, Celtic Knot and F-1 Jet convert in every look
  at the least work memory a conversion has (6 KB, Application's
  `kMinWorkMemory`; Lines at Tier 5). Before the change all but F-1 Jet were
  refused at 6 KB in Crosshatch.
* **Reads** (`line_route_reads_each_stroke_about_once_with_an_arena`):
  * Portrait: 13,856 reads without the cache and 1,142 with it at Tier 2;
    6,924 and 1,014 at Tier 5;
  * Fine Texture: 92,404 and 12,207 at Tier 2.

  On the model of the device heap (`memory_with_the_access_point_on…`,
  every look at each memory), the route makes 4.2 reads a stroke. Without
  the pre-split it makes 9.3, and the store's own figure before the cache
  was about 16.
* **Blank paper** (`join_rule_blank_paper_of_every_look_is_measured`, nine
  regression pictures, against VER-000112):
  * Lines Tier 1: 2,808 units, unchanged;
  * Lines Tier 5: 9,098 to 9,558 units (more parts);
  * Crosshatch: 2,943 to 2,633 units (smaller tiles);
  * Pattern, vector and gallery: unchanged.
* **Coarser ink map at 6 KB.** The planner's ink map takes a quarter of
  the work memory (`inkCellFor`). At 6 KB a 160-pixel picture's map is in
  2-pixel cells, so a way over its ink can stray onto paper the map shows
  as inked. The blank paper measured beyond the counted bridges is then up
  to 1.2 % of the path, against under 1 % with 1-pixel cells (the test
  allows 1 % per pixel of cell). The rule is the same; the map is coarser.
  A 1-pixel map at 6 KB leaves the route less memory and draws more blank
  paper in all (Pagoda Crosshatch 1,106 units against 859).
* **Device time is not measured here.** The board has to measure it again:
  the reads the cache saves are seeks on the memory card, and the strict
  route's longer path (more retracing) remains.

## Rejected

* **A larger stack for the conversion task.** It costs 4 KB or more of the
  heap the arena needs. The depth would still grow with the picture.
* **Halving by the middle of the box** (a partition with no sort). Its
  uneven halves drew more blank paper: Landscape at Tier 1, halved once
  either way, went from 114 to 189 units. Together with halving every part
  as large as one that did not fit, Lines Tier 1 had 15 % more.
* **Halving every part as large as one that did not fit.** Lines Tier 5
  had 8 % more blank paper.
* **A cache allowed to take the heap.** On the model of the device with
  the access point on, it took the network's reserve.
* **A 1-pixel ink map at the least memory.** It left the route too little
  memory and drew more blank paper in all.
