# WORK-000140: Lowest free heap since start: what the figure is made of, and the whole conversion task in the stage figures

**Test-Run:** 20261208T214809-3465100
**Status:** needs-review
**Type:** investigation
**Request:** requests/processing/2026-12-06-the-board-s-lowest-free-heap-s-req-chat-20261206-013.md
**Requirements:** SOT-DIAG-001
**Evidence:** VER-000153
**Test-Suites:** sot_unit, sot_integration, sot_simulator, sot_firmware

## Scope

The console's `min` (`/diagnostics` `min_free_heap`) read about 7.1 KB after a
Crosshatch conversion with the access point on, none of whose stages had gone
below 16 KB. Find out whether free memory really is that low for a moment
outside the stage marks or whether the figure only looks low; make the
conversion task's time before the first and after the last stage mark
visible; say in the documents what `min` can claim. Diagnostics only: no
behaviour changes, and a real 7 KB moment is reported before anything is
changed for it.

## State (2026-12-08)

The change is in the shared tree (the four files that REQ-CHAT-20261206-014
held were free once that request was committed as 44ecbab and released; they
are registered for this request). The board run was made by the coordinator
on the two images named below; this session did not touch the board. The
7.1 KB of the request was not read in any of its 15 starts. The completion
gate passes on this code (`evidence/gates/WORK-000140.json`); the work is
parked for the owner's decision on what to do about the reading
("Escalation" below).

## Findings

What the figure is (read in ESP-IDF 5.5 `components/heap` and the firmware):

- `heap_caps_get_minimum_free_size()` is the sum of every matching region's
  own lowest free amount, each lowered only by an allocation in that region;
  `heap_caps_monitor_local_minimum_free_size_start()` sets each to what the
  region has free now. The figure is never above the least that was free at
  one moment and below it whenever two regions were low at different
  moments of one period; the difference is at most what the other regions
  had free at the moment free memory was lowest.
- The firmware's `min` was the lowest of such sums, read at each of the
  pipeline's own marks (frame, convert, strokes, plan, done for these
  looks). Everything from the last mark of one conversion to
  the `frame` of the next was ONE period with no line of its own.
- The stage table was restarted only by a `frame` mark, and the period's
  figure was read twice, a heap walk apart.

What the board showed (2026-12-08, the coordinator's run; logs
`heapmin-stock.log`, `heapmin-stock-b.log`, `heapmin-all.log`, each line
checked here against the summary in `docs/PERFORMANCE.md`):

- 30 conversions in 15 fresh starts (F-1 Jet, Pattern then Crosshatch, access
  point on, nobody joined, memory card in), all made, `heap watch: on`
  answered every time, none of the script's trouble lines. The logs do
  not hold the count of failed allocations: not read.
- Shipped libraries, 10 starts: 10 heap regions; the lowest period is `read`,
  21,096 to 21,240 B; the time that had no mark before, read as one period as
  the old firmware did, 21,016 to 21,164 B (36 to 112 B below the lowest of
  its parts).
- Rebuilt libraries (`all`), 5 starts: 4 regions; the lowest period is `plan`,
  24,172 to 24,200 B (Pattern) and 26,096 to 26,168 B (Crosshatch); the
  unmarked time as one period 29,980 to 31,472 B (0 to 44 B below its parts).
- At the end of every one of the 300 periods one region (3ffe4350 to
  40000000) held all the free memory but 116 to 812 B (shipped) and 112 to
  788 B (`all`). With the access point on the figure is therefore the
  lowest free memory to within 1 KB on this board.
- The watch costs no heap (`heap` before and after `heap watch on` is the
  same in all 15 starts); `ready:` of the image `all` reads 166,020 against
  166,172 of the image the board had before, the 128 B of static memory and
  their rounding.

What that says about the request's 7.1 KB, and what it does not:

- It is not the adding-up. On the old builds too the regions beside the last
  one were full with the access point on (at most 580 and 360 B outside it
  in the two heap maps of 88cbcf7, `tmp/memtest/apcycle-88cbcf7.log`; assumed
  the same on 1f7d8ff and f39efa7, not measured there). Free memory was
  between 7.1 and about 8 KB at one moment: the reading was real.
- Corrected against the first hand-back: in `tmp/memtest/apdip-f39efa7.log`
  the 14.7 KB read after Pattern is Pattern's own `plan` figure, a stage. Only
  the 7,156 after the Crosshatch of start 1 lay below every stage. On record
  in all: 7,120 (1f7d8ff), 7,152 and 7,156 (f39efa7), 3 of the 14 starts of
  this kind of sequence on those builds with the shipped libraries
  (`looksnew-*.log`, `apdip-f39efa7*.log`), each after the Crosshatch that
  followed a Pattern; the same amount each time, about 19.4 KB below the
  26.6 KB free with the arena held.
- What took it is NOT ESTABLISHED. The candidate, from reading f39efa7: the
  arena's placement with its spacer (`ScratchArena::addLocked`,
  `core/common/arena.cpp`; `kSpacerKeep` in `core/application/app.cpp`). When
  the heap has 8 KB more than its largest block, the block's bottom is taken
  first for the moment of the arena's allocation: 45,044 - 25,776 - 1,024 -
  64 = 18,180 B there. The heap had between 52.4 and 54.9 KB at that point
  and needed 53,236 B, so the condition may have been met in some starts
  only. Against it: by the rule 9.3 KB or more stay free (the first
  hand-back's 8.7 KB was a wrong step size), and the readings are 2.1 KB
  lower. The picture's read is not it: the picture goes into the arena.
- NOT REPRODUCED, and today's runs do not pass through the old situation.
  Checked against the code: the read and the arena's rules are unchanged
  since f39efa7 (`runProcessing`, `reserveScratchFor`, `core/common`), but
  the firmware with the shipped libraries now has 62.9 KB free with the
  access point on where f39efa7 had 67.6 KB (a03d272, 9e850c4 and 10edc94:
  the page server's listen, the texts and the session's memory made at the
  start), so 47.6 KB when the task starts; the arena's rule finds 23.0 KB
  beside its least reserve of 24 KB, less than the 25,776 B it needs, and
  the conversion is made without an arena (no `Scratch arena` line, 263
  movements instead of 239, the canvas's room and the whole picture on the
  heap in `read`: that is the 21.1 KB). With the rebuilt libraries the arena
  is made (25,776 B) but without the spacer (59.3 KB free, largest block
  53,236 B). At 3 in 14, ten starts without the reading are also too few to
  tell. If the same 19.4 KB were taken at today's lowest moment with the
  shipped libraries, about 1.7 KB would be left: not observed, a reason to
  look.
- No mark was added inside a period: no period read low, and the `arena`
  period already holds the placement alone. The code of the images that
  ran on the board is the code of this change.

## Implementation

- `core/diagnostics/heap_periods.h`, `.cpp` (new): `HeapPeriods`, the named
  periods of a conversion (16 instead of 8 stages), the time between two
  conversions as the next one's first period (`before`), the lowest reading
  since start and the period it was made in. Allocates nothing; portable.
- `core/application/app.cpp`: the conversion task marks what it does around
  the pipeline: `start` (first thing), `arena`, `read`, the pipeline's
  stages through it, `store`, the end as its last thing before it reports
  done; a conversion made again ends the failed attempt's periods and
  begins with `again`. `core/image/image.h`: the comment of `stageMark`.
- `firmware/src/esp_platform.cpp`, `.h`: the monitor keeps its periods in
  `HeapPeriods`; one reading per period for the table and for `min`;
  `lowestWhere()`; `watchRegions()` / `printRegions()` (every region's free
  bytes and own lowest point, read past heap_caps and accepted only when
  they add up to heap_caps' figures).
- `firmware/src/main.cpp`: `heap` says where `min` was read; `heap regions`;
  `heap watch on|off`.
- `docs/requirements/sketch_o_tron.md` (SOT-DIAG-001), `docs/API.md`
  (`min_free_heap`, `conversion_stages`), `docs/BUILD_AND_TEST.md` (console).

What it costs on the device, measured on the build (`pio run -e cyd`, this
change against 5224683): 128 bytes of static RAM (82,716 against 82,588:
the table of 16 periods and where the lowest was read), so the heap is 128
bytes smaller; 2,944 bytes of flash; no allocation. The watch keeps
nothing; while it is on, each mark prints one line from the conversion's
task. The stack frame at the pipeline's marks is smaller than before (the
200-byte line buffer is now only in the function that prints at the end).

## Tests

- New: `tests/unit/test_heap_periods.cpp` (5 cases: the table, where the
  lowest was read, more periods than the table holds, a conversion made
  again, and the sum of two regions' lowest points over one long period
  against two short ones);
  `memory_the_conversion_task_marks_everything_it_does_around_the_pipeline`
  in `tests/unit/test_memory.cpp` (the marks of a Crosshatch conversion on
  the heap model: `start arena read frame convert strokes plan done store
  <end>`; nothing asked of the heap before the first, nothing taken after
  the last).
- `20261208T214809-3465100` (linked): t2 for the request in the private
  tree `build/heapmin-debug` after a build of it, on the change as applied
  to 44ecbab: 10 groups, all PASS (`sot_unit` 289 cases, `sot_integration`
  99, `sot_simulator` 45, `sot_image_regression` 4, `sot_web` 40 checks,
  `sot_firmware/build`, and the four process and documentation audits).
  Classification PASS.
- The run's browser group starts `build/debug/sketch-o-tron-sim` whatever
  the build tree (the manifest names that path): the shared tree's
  simulator of 2026-12-07 22:24, without this change. The same test was
  therefore run directly on this change's simulator, `node
  tests/web/e2e.mjs build/heapmin-debug/sketch-o-tron-sim`: 40 checks, all
  passed (no run id).
- `pio run -e cyd` on the shared tree with the change, in
  `build/heapmin-pio`: SUCCESS, `firmware.bin` 2,212,816 of 2,621,440
  bytes (the size of the image that ran on the board); the run's
  `sot_firmware/build` group is the same build again.
- The documents were worded after the linked run (two sentences of
  `docs/PERFORMANCE.md`, one of the audit; the run's fingerprint is of the
  code paths, which did not change); `drift_detect.py`, `doc_integrity.py`
  and `invariant_check.py` were run by hand after that.

## The board run (the coordinator's; this session does not touch the board)

`heapmin.py <label> [n] [looks]`, a variant of `tmp/memtest/apdip.py`: per
fresh start F-1 Jet, Pattern then Crosshatch with the access point on and
`heap watch on`; for every conversion each period's figure with the regions
behind it, and the figure the firmware of before would have had for the
time without a mark, from the same readings. Script, logs and patch are
copied into the evidence.

The images, built from the scratch worktree (5224683 plus this change; the
firmware's sources are the same at 44ecbab) with `firmware/sdk_build.py`
into a private library directory, application only, both passing the
upload tool's checks:

- shipped libraries: `firmware.bin`, 2,212,816 bytes, sha256
  7ea94806afac38b155ea69cb9ddde4e3e00467bba1b0bdb6953219bb8ab45f23
- rebuilt libraries (`all`): `firmware.bin`, 2,226,464 bytes, sha256
  01ff71cddbc7c51a48910565e8c3372a3d31dcd92b2cfe5823cc240a9e6b2059

After the runs the coordinator wrote back the image the board had before
(`build/sdk/out/worktree/all/firmware.bin`, 2,223,360 bytes, sha256
e7822196abc1fb016094d735f909f253203c5ea97b22287ef40d2227c3469ecc;
`boot-restore.log`: `ready: free heap 166172, largest block 73716`,
libraries `all`). The board does not hold this change.

Not run on the board: Wi-Fi off, a phone joined, Lines, an upload; the old
builds with the marks.

## Regression impact and documentation

- `GET /diagnostics` `runtime.conversion_stages` has more entries and new
  names (`before`, `start`, `arena`, `read`, `store`, `again`); the page
  does not read it. `tmp/memtest` scripts that parse `last conversion,`
  lines keep working (same line format, more lines).
- No behaviour of a conversion changes: the marks call the platform and
  nothing else.
- `min` of this firmware is never below what the firmware before read in
  the same situation: figures of the two are not comparable one to one.
- `docs/PERFORMANCE.md` ("What the lowest free heap is, and a conversion's
  periods on the board", and the note at the head of "Memory on the
  device"); `docs/audits/memory-pipeline-audit.md` (16.12, and the rows of
  16.10 and 16.11 that quoted 13,580, 10,452, 14,568 and 7,120 as lowest
  free memory now say what was read; no number changed).

## Escalation 2026-12-08

Reason: the request's central reading could not be reproduced, and the
finding is that it was real. The request asks for a real 7 KB moment to be
reported before behaviour is changed for it; what to do next is board time
or a change of a conversion's behaviour, and is the owner's to decide. What
the request asked to be built is done and verified: the whole conversion
task is in the periods, `heap` says where `min` was read, the documents say
what the figure can claim, and the completion gate passes on this code.

Evidence: `evidence/VER-000153-work-000140-pass.md` and its folder (the
three board logs; the earlier logs with 7,120, 7,152 and 7,156; the heap
maps of 88cbcf7); "Findings" above; `docs/PERFORMANCE.md`, "What the lowest
free heap is, and a conversion's periods on the board".

The reading in short: on 1f7d8ff and f39efa7 with the shipped libraries,
in 3 of 14 starts, free memory was between 7.1 and about 8 KB at one moment
outside the stage marks (the regions' adding-up accounts for less than 1 KB
of it, by the heap maps of the time and today's region figures). What took
the 19.4 KB is not established; the candidate is the arena's placement with
its spacer. On today's code it was not read in 30 conversions, and today's
runs do not pass through the old situation.

Options:

(A) Close as it is. Nothing more is run. If the low reading returns, `heap`
    names its period and `heap watch on` its regions.
(B) Look for it on the board before anything else: f39efa7 (or 1f7d8ff)
    with the marks of this change ported onto it, the shipped libraries,
    the request's sequence, about 20 starts with `heap watch on`. If the
    candidate is right the period `arena` reads the 7 to 9 KB. Needs the
    board for about an hour and its firmware written twice.
(C) Change the arena's placement so that it keeps the network's share as
    well while the Wi-Fi is on (`kSpacerKeep` plus `kWifiHeapKeep`: the
    spacer only when 16 KB stay free beside the largest block), without
    having seen it on the board. A change of behaviour: the arena is then
    placed at the bottom of its block more often with the Wi-Fi on, which
    costs the largest block left for the picture and the planning; it needs
    its own board run. Not recommended before (B).

## Traceability

REQ-CHAT-20261206-013 -> SOT-DIAG-001 -> WORK-000140 -> VER-000153

## Transitions

- 2026-12-09T01:17:45.955218+00:00 created in active by agent-dev-20261208201716-bb667b
- 2026-12-09T02:55:31.902179+00:00 active -> needs-review by agent-dev-20261208201716-bb667b: The 7.1 KB was not reproduced on today's code (30 conversions in 15 starts) and was real on the builds it was read on (the regions' adding-up accounts for less than 1 KB of it); what took the memory is not established (candidate: the arena's placement with its spacer). The diagnostics and documents the request asked for are done, verified on host and board, and pass the completion gate. Owner to decide: (A) close as it is, (B) look for it on the board on f39efa7 with the marks ported, (C) make the placement keep the network's share while the Wi-Fi is on. See WORK-000140, Escalation 2026-12-08.
