# WORK-000135: Host-budget cases: the store has the board's root, so their figures are the same wherever the tree is

**Test-Run:** 20261207T010552-1261898
**Test-Run:** 20261207T011242-1287898
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-two-host-budget-unit-cases-sti-req-chat-20261206-017.md
**Requirements:** SOT-STO-003
**Evidence:** VER-000145
**Test-Suites:** sot_unit
**Investigation-Outcome:** FIX_IMPLEMENTED

## Scope

Two unit cases count the host's heap (`HeapBudget`) around a store whose
root was the test's scratch directory, so the directory's path (the source
tree's path and the process id) was in their figures:
`line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image`
(`tests/unit/test_line_drawing.cpp`) and
`storage_a_stored_picture_is_read_into_a_canvas_a_row_at_a_time`
(`tests/unit/test_storage.cpp`); REQ-CHAT-20261206-012 (WORK-000132) had
found them and left them. Take the path out of what they count, the way
that request did for the heap model cases, without changing the budget
either case holds its figure against; measure before and after at two tree
path lengths; add a check that fails when the dependence comes back;
re-record the figures the documents hold.

Tests and their support code only: nothing under `core/`, `ui/cyd/` or
`firmware/` is changed, so no firmware build belongs to this work. The
board was not touched.

## Investigation

All figures are the host counter's (`tests/support/alloc_track.h`), from
38c9e29 in two clean git worktrees at paths of 36 and 108 characters, each
with its own build directory (Debug), and with the scratch directory's path
set to a given length by a switch that is not in the sources
(`evidence/VER-000145/method.txt`).

OBSERVED FACT (before; `before.txt`). The whole unit binary passes in both
trees (276 cases). Eleven printed lines differ between them, all of the two
cases: photo_detail's peak at each tier (25,712 / 25,712 / 16,224 / 9,240 /
5,624 bytes at 36 characters, 25,856 / 25,856 / 16,352 / 9,344 / 5,736 at
108), portrait's at tiers 1 and 2, fine_texture's at tiers 3 and 5, and the
read of a picture that is copied (168 against 240 bytes). The worst peak per
tier is the same in both (28,328 / 28,328 / 17,744 / 10,608 / 7,032). The
two cases alone print what they print in the whole binary.

OBSERVED FACT (before, by path length; `sweep-before.txt`, 53 lengths from
1 to 4,000 characters). The worst peak per tier does move with a longer
path: Tier 4 and Tier 5 from 200 characters on (10,664 and 7,080), 7,160 of
7,168 at 240 and 241, and from a scratch directory path of **242
characters** on the first case fails with `geometric tier 5:
out_of_memory`, at every length tried up to 4,000 (more pictures from
1,000). A scratch directory is `<tree>/tmp/tests/line_drawing_mem-<process
id>`, 35 characters beyond the tree's path with a seven-digit process id:
the case failed in any tree at about 207 characters or more. This is the
figure the request said was not measured. The second case cannot fail
below the host's longest path (4,104 of 8,192 bytes at 4,000 characters);
its recorded figure was the directory's.

OBSERVED FACT (cause). `PosixFileSystem` makes `root + path` as a string
for every operation; the stroke store's writes (`writeFile`, then
`appendFile`, which makes it twice) and the library's open of the picture
file are inside the count. The board's file system layer makes such a
string too (Arduino's VFS, `malloc(strlen(mount point) + strlen(path) +
1)` in `vfs_api.cpp`), of `/littlefs` or `/sd` and the path. Nothing made
on first use is inside either count today: the checks added for it (below)
pass in every run.

## Implementation

- `tests/support/fixtures.h`, `fixtures.cpp`: `BoardDir` (a scratch
  directory entered as the working directory until the object goes or
  `leave()`), `kBoardInternal` (`_littlefs`) and `kBoardCard` (`_sd`),
  relative roots as long as the board's mount points. The same thing as
  `ModelDir`, `kModelInternal` and `kModelCard` of
  `tests/unit/test_memory.cpp`, under other names: that file is registered
  to REQ-CHAT-20261206-014, whose owner asked that it be left alone (message
  MSG-45309bcfe7) and leaves the three items as they are, so they can be
  replaced by these once the file is free.
- `tests/support/alloc_track.h`: `heapRequestsOf(work)`, the heap model's
  history of a piece of work as one number (a model of one large region,
  on for the work alone).
- `tests/unit/test_line_drawing.cpp`: the stages' run is
  `stagesWithinTheTier()`, used by the case and by its check: a store with
  the root `kBoardInternal` (a conversion's scratch files are on the
  internal store), the stroke file under the pipeline's name
  (`/tmp/strokes-lines.scratch`; it was `/tmp/l.scratch`, 12 characters
  shorter than the board's), the tier's need as the cap as before, and a
  failure when the run ends with a block it made still held. The case
  enters a `BoardDir`. New case
  `line_drawing_memory_is_the_same_wherever_the_tree_is_and_whatever_ran_before`.
- `tests/unit/test_storage.cpp`: `BoardLibRig` (a library on a store with
  the root `kBoardInternal`: the library is on the internal store without a
  card, the longer mount point) and `readIntoCanvas()` (the counted read,
  which ends with nothing it made still held), used by the case and by its
  check. The bound stays 8,192 bytes. New case
  `storage_a_stored_picture_read_is_the_same_wherever_the_tree_is_and_whatever_ran_before`.
  The case's `system("rm -rf ...")` went with it (`scratchDir()` empties
  the directory).
- No limit, need or bound was changed.

## Tests

- After, in the two trees (`after.txt`): the whole binary passes in both
  (278 cases) and none of the 794 printed lines differs between them, run
  times apart. The two cases and their two checks print the same 56 lines
  in the whole binary and each alone in its own process, in both trees, and
  at each of 31 scratch directory path lengths from 1 to 4,000 characters.

  | | Before, 36 characters | Before, 108 | After, 36 and 108 |
  |---|---|---|---|
  | Stages A-C, worst peak per tier | 28,328 / 28,328 / 17,744 / 10,608 / 7,032 | the same | the same |
  | photo_detail, tiers 1 to 5 | 25,712 / 25,712 / 16,224 / 9,240 / 5,624 | 25,856 / 25,856 / 16,352 / 9,344 / 5,736 | 25,664 / 25,664 / 16,224 / 9,240 / 5,624 |
  | portrait, tiers 1 and 2 | 26,024 / 26,024 | 26,128 / 26,128 | 26,024 / 26,024 |
  | fine_texture, tiers 3 and 5 | 16,224 / 5,664 | 16,320 / 5,744 | 16,224 / 5,664 |
  | Picture read, copied (160 x 107, 37 x 23) | 168 | 240 | 112 |
  | Picture read, reduced (160 x 160, 90 x 150) | 6,008 / 3,640 | the same | the same |
  | First failing scratch directory path | 242 characters | | none to 4,000 |

  The after figures are the before figures of a scratch directory path of
  1 to 40 characters (`sweep-before.txt`), the read's of 1 to 10.
- The new cases do the work in two scratch directories whose names differ
  by 180 characters and fail unless both ask the heap for the same blocks
  in the same order and reach the same peak; the counted work fails when a
  block it made is still held at its end.
- Mutations (`mutations.txt`): the directory put back as the stages'
  store's root, and as the rig's: the check fails (photo_detail 25,744
  against 26,096 at Tier 1, 5,624 against 5,976 at Tier 5; the read 168
  against 352) while the case itself still passes in a tree this short, as
  before. A block made on first use inside the count: the case or check
  that runs the work first in its process fails ("something made inside
  the count is still held"), in either order.
- Not tested: a tree at a path of more than 200 characters as a real
  checkout (the lengths above 108 are scratch directory paths set by the
  switch); Release (built and run in Debug only).

## Neighbouring cases

- OBSERVED FACT, NOT changed (`route-neighbour.txt`):
  `line_route_memory_stays_within_the_tier` has the same kind of store.
  Everything the five `line_route_*` cases print is the same at scratch
  directory paths of 1 to 600 characters (ten lengths) and in the two
  trees; one picture's peak moves at 800 (fine_texture at Tier 5: 5,544 to
  5,704), the case passes at 1,000 and fails at 1,500. A tree would need a
  path of about 767 characters. JUDGMENT: not worth a request of its own;
  the same three lines when that file is next changed. Not measured: the
  lengths between 600 and 800 and between 1,000 and 1,500.
- `ModelDir` of `tests/unit/test_memory.cpp` duplicates `BoardDir` until
  that file is free (see Implementation).

## Regression impact and documentation

- The two cases' figures change once, downwards or not at all: the worst
  peak per tier, which the documents quote, is unchanged; the read of a
  copied picture is 112 bytes where 168 was recorded.
- A case in a `BoardDir` changes the process's working directory and puts
  it back; the unit tests run their cases in one thread, one after another.
- `docs/requirements/sketch_o_tron.md` (SOT-STO-003: the same rule for a
  case that counts the host's heap around a store; the four cases named),
  `docs/BUILD_AND_TEST.md` (the rule, the two checks, the route's case),
  `docs/PERFORMANCE.md` (new section with the before and after figures;
  168 re-recorded as 112 and said so; the paragraph of
  REQ-CHAT-20261206-012 that said the two cases were left),
  `docs/IMAGE_PROCESSING.md` (168 to 112).
- No ADR: no architecture changes.

## Traceability

REQ-CHAT-20261206-017 -> SOT-STO-003 -> WORK-000135 -> VER-000145 (PASS; test runs 20261207T010552-1261898, 20261207T011242-1287898)

## Transitions

- 2026-12-07T05:50:15.919304+00:00 created in active by agent-dev-20261206221508-00d719
- 2026-12-07T06:18:32.001804+00:00 active -> completed by agent-dev-20261206221508-00d719
