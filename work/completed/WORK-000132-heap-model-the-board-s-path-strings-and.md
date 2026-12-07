# WORK-000132: Heap model: the board's path strings and tables made before it, not the host's; the same model wherever the tree is

**Test-Run:** 20261206T231636-409216
**Test-Run:** 20261206T233015-822257
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-the-unit-case-memory-line-draw-req-chat-20261206-012.md
**Requirements:** SOT-STO-003
**Evidence:** VER-000141
**Test-Suites:** sot_unit
**Investigation-Outcome:** FIX_IMPLEMENTED

## Scope

The unit case `memory_line_drawings_go_through_an_access_point_cycle`
(`tests/unit/test_memory.cpp`) passed in the repository's directory and
failed in a copy of the same commit at another path. Reproduce it at several
path lengths, find what made the result differ, say whether the board is
affected, make the result independent of the tree's place and of the cases
run before, without weakening what the case checks, add a check that finds
such a dependence, and look at the neighbouring cases.

Tests and their support code only: nothing under `core/`, `ui/cyd/` or
`firmware/` is changed, so no firmware build belongs to this work. The board
was not touched.

## Investigation

OBSERVED FACT (reproduction; e4a0d47 unchanged, git worktrees under
`tmp/req012/`, private build directories; `evidence/VER-000141/reproduction.txt`):

| Tree's path | Debug, whole binary | Debug, the case alone | Release, whole | Release, alone |
|---|---|---|---|---|
| 36 characters | 259 of 259 | passes | 259 of 259 | passes |
| 44 characters | the case FAILS | passes | the case FAILS | passes |
| 103 characters | 259 of 259 | passes | 259 of 259 | passes |

- The failing check is the same every time:
  `test_memory.cpp:1058: REQUIRE(preview.create(168, 120, 0xC9))`, in
  `boardSequence()`'s "access point off" step of the 86 KB idle run: the
  Picture screen's 20,160-byte buffer cannot be made again. The largest free
  block of the model after Crosshatch with the access point on was 19,448
  bytes there; in the same tree with the case alone 32,760.
- It also fails with only the `memory_` group.
- a03d272 (HEAD moved during the work) unchanged, tree at 44 characters:
  the same failure, 267 of 268. There the case fails when it runs after any
  one of the three earlier cases that run the model, and passes after each
  of the 26 other cases with "memory" in the name that come before it.

OBSERVED FACT (cause; `cause.txt`, `sweep-by-root-length.txt`). Two things
of the host were in the model's heap, and a third in passing:

1. **The scratch directory's path.** The model's two stores were
   `PosixFileSystem` roots under `scratchDir("memmodel")`, that is
   `<tree>/tmp/tests/memmodel-<process id>/int` and `/card`. The host file
   system code makes `root + path` as a string for every operation
   (`PosixFileSystem::resolve`) and keeps the root; those strings were
   allocated on the model's heap. Their size followed the tree's path and
   the number of digits of the process id (87 bytes asked for a path at a
   root of 63 characters, 95 at 71), so they fell in other size classes and
   other places. With the root's length set by a lab switch (1 to 160
   characters; the nine model cases in one process and each alone; 1,600
   processes) the model printed 77 different sets of figures. The largest
   free block after Crosshatch with the access point on at 86 KB idle was
   17,400 to 45,048 bytes by the length alone. The case failed at roots of
   68 to 74 characters after another model case (a tree of 41 to 47
   characters with a seven-digit process id) and at 116 to 123 alone (a tree
   of 89 to 96), always at the line above. No other model case failed at any
   length. The repository's directory gives 48 to 50.
2. **Tables the application makes once, on first use, for the life of the
   process**: `lineTiers()` 240 bytes and `sampleArtworks()` 64 from
   `Application::start()`; `looks()` 1,344, `builtinProfiles()` 2,080 and two
   31-byte names from the first conversion. Six blocks, 3,984 bytes, in the
   heap of the first model a process ran and of none after it ("after start:
   free 187,540" against 187,868). So the same case had another heap alone
   than after another model case: the "state left by an earlier case".
3. The test's own copy of a refused conversion's message (`r.status = ...`)
   was allocated while the model was on and held after it (two blocks of 48
   bytes in later models of a whole run).

OBSERVED FACT: not the cause: the host allocator's addresses or order (the
same root length gave the same figures in separate processes), the build
kind (Debug and Release fail in the same tree), `__FILE__` (not allocated).
The small-string limit matters only in that every old root was longer than
15 characters, so every one of those strings was on the heap.

OBSERVED FACT (the board, read in the code, nothing measured on it):

- The board's paths do not depend on any directory: the firmware mounts
  `/littlefs` and `/sd` (`firmware/src/esp_platform.cpp`), and the Arduino
  file system layer allocates mount point + path for every operation
  (`vfs_api.cpp`, `malloc(strlen(_mountpoint) + strlen(path) + 1)`). The
  same kind of short-lived string exists there, at a fixed length. The
  application keeps no string per path of its own beyond its fixed names.
- The tables of point 2 are made on the board as it starts
  (`Application::start()`; `Ui::begin()` calls `looks()`, which builds the
  presets), before any idle figure is read. An idle figure the model is
  filled to therefore already has them.

So the failure is an artefact of the host tests: the board cannot see the
host's directory, and no defect of `core/` is behind it. What the sweep
does show about the board's kind of heap is what
`docs/PERFORMANCE.md` already said of the model: at about 86 KB idle,
whether a 20 KB block is left after an access point cycle hangs on where a
few small blocks fall.

HYPOTHESIS (not measured on the board): a board in that state would not
make the Picture screen's buffer again when the access point goes off;
`ui/cyd/ui_kiosk.cpp` (`kioskPictureBuffer`) then shows the thumbnail in
its place. No such round was seen or tried in this work.

## Implementation

- `tests/unit/test_memory.cpp`
  - `ModelDir`: a model's run has its scratch directory as the working
    directory (restored at the end; a failure to restore fails the case),
    and the stores' roots are the relative names `_littlefs` and `_sd`, as
    long as the board's `/littlefs` and `/sd`. The strings the host file
    system makes are then of the board's size, and neither the tree's path
    nor the process id is in any of them. `boardSequence()` and the import
    case's `attempt()` use it.
  - `makeProcessTables()`: the tables of point 2 are made before a model
    starts (`ModelOn`), as the board has them before its idle figure.
  - `ModelOn`'s end: a block made on the model's heap and still held when
    the model ends fails the case and is listed (`LAB held ...`). This is
    what finds a new process-lifetime allocation; the fix for one is a line
    in `makeProcessTables()`, or a bug in the code that keeps it.
  - `keepStatus()`: the test's copy of a status goes into a string reserved
    before the model started (point 3).
  - `printRuns` prints each run's `history`.
  - New case
    `memory_the_model_is_the_same_wherever_the_tree_is_and_whatever_ran_before`
    (below).
  - The body of `memory_line_drawings_go_through_an_access_point_cycle` is
    not changed: the same sequence, idle figures and checks.
- `tests/support/alloc_track.h`, `tests/support/test_main.cpp`:
  `heapModelUsed()` (blocks in use, pins apart), `heapModelListUsed()`,
  `heapModelHistory()` (a digest of every request the model got and the
  place it gave: size, address, refusal, release, resize, in order);
  `heapModelBegin()` starts every model from the same state (tag, pins,
  lowest free, history), also after a model that was left by a failed
  `REQUIRE`.

## Tests

- New: `memory_the_model_is_the_same_wherever_the_tree_is_and_whatever_ran_before`
  runs one board sequence (Lines, access point on, upload, the uploaded
  picture, Lines, Crosshatch, access point off, Lines; 90 KB idle) three
  times in one process: first, again, and from a scratch directory 60
  characters longer. Idle heap, every figure of every step and the history
  digest must be the same. About 4.4 s in Debug.
- OBSERVED FACT (`after-the-change.txt`; a03d272 plus this change in the
  repository's directory and in worktrees at 38, 44 and 103 characters,
  Debug and Release, eight builds): the whole binary 268 of 268 in each;
  the access point cycle case alone passes in each with the same figures
  (md5 of its lab output 49eb21aecffb in all eight); the ten model cases in
  one process print the same figures in the four trees per build kind, 21
  history digests each; the case's figures alone and among the ten are the
  same lines; the new case's digest is febed90e3b421760 in all 24 rounds.
  e4a0d47 plus the change: the same figures with the scratch directory on
  ext4 and on tmpfs.
- OBSERVED FACT (`mutations.txt`; each mutation alone, in a scratch
  worktree): absolute roots again: the new case fails (idle heap 90,104
  against 86,008 and every step). `makeProcessTables()` not called: the
  first model fails with "6 block(s), 3984 bytes, made on the model's heap
  are still held at its end" and the new case's rounds differ. A block kept
  per conversion on the main loop (a mutation of `core/`, not kept):
  `memory_line_drawings_go_through_an_access_point_cycle` fails
  `r.keptBlocks == 0u` 24 times. The case still finds what it is there for.
- The t2 run on the final files is linked above (**Test-Run:**).

## Neighbouring cases

- The nine cases on the model (`neighbours.txt` A): every one printed other
  figures at other root lengths before; only the access point cycle case
  changed between pass and fail. All go through `boardSequence()` or
  `attempt()` and are covered by the change.
- OBSERVED FACT, NOT changed (`neighbours.txt` B): two cases that count the
  host heap around a `PosixFileSystem` under the scratch directory, not on
  the model, still have the path in single figures:
  `line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image`
  (for example photo_detail at Tier 5: 5,624 bytes with the tree at 23
  characters, 5,720 at 103; the worst peak per tier is the same in the four
  trees, 7,032 of 7,168 at Tier 5) and
  `storage_a_stored_picture_is_read_into_a_canvas_a_row_at_a_time` (152
  against 232 bytes of 8,192). With the lab switch they, the `line_route_*`
  cases, `join_rule_gallery_pictures_convert_*` and `stack_budget_*` passed
  at scratch roots of 5, 60, 120 and 200 characters, and
  `memory_every_style_at_its_densest_converts_within_the_device_heap` and
  `memory_line_drawing_at_each_tier_converts_within_the_device_heap` printed
  the same peaks at roots of 5 to 200.
- OBSERVED FACT, not looked into (`neighbours.txt` C): the lowest free heap
  of `memory_a_phone_picture_is_imported_with_the_access_point_on` is 64 to
  88 bytes lower in Release than in Debug, before and after this change.

## Regression impact and documentation

- The model's figures change once: every model now has the board's path
  lengths and no table of the process in it. The access point cycle at 86,
  90 and 94 KB idle: largest block after Crosshatch with the access point
  on 32,760 / 31,736 / 38,904; after it goes off 18,424 / 36,856 / 43,000;
  lowest free during Lines with the access point on 8,168 and 7,940 /
  10,596 and 10,660 / 7,912 and 8,024 (floor 4,096). No case's limit was
  changed.
- A model's run changes the process's working directory and puts it back;
  the unit tests run their cases in one thread, one after another.
- `docs/requirements/sketch_o_tron.md` (SOT-STO-003: what the model is asked
  for is the board's, never the host's; the two cases named),
  `docs/BUILD_AND_TEST.md` (the model and the host; `history`, `LAB held`),
  `docs/PERFORMANCE.md` (the measurements, the new figures of the cycle,
  what the earlier model figures were taken with, what is left).
- No ADR: no architecture changes.

## Open

- The host-budget cases under "Neighbouring cases" still have the tree's
  path in single figures. Not measured: at which path length, if at any, one
  of them would fail. The same treatment (`ModelDir`, moved to
  `tests/support/fixtures.*`) would take the path out of them; it changes
  figures recorded in `docs/PERFORMANCE.md` by some tens of bytes.
- The Debug/Release difference of the import case's lowest free heap.
- Nothing here was verified on the board; nothing here needs it.

## Traceability

REQ-CHAT-20261206-012 -> SOT-STO-003 -> WORK-000132 -> VER-000141

## Transitions

- 2026-12-07T04:02:29.336192+00:00 created in active by agent-dev-20261206221508-00d719
- 2026-12-07T04:34:57.847976+00:00 active -> completed by agent-dev-20261206221508-00d719
