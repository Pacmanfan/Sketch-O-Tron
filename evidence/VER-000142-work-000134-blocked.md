# VER-000142: WORK-000134 verification

**Status:** BLOCKED
**Requirements:** SOT-IMG-004
**Work:** WORK-000134
**Command:** `in a clean worktree of 8fb05dd with tools/test_req015_lab.cpp added to tests/unit/ (scratch, not part of the sources): SOT_REQ015=1 sot_unit_tests req015_lab; unchanged: sot_unit_tests join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack. No scripts/run_tests.py run: nothing in the tree changed but this request's records.`
**Result:** BLOCKED on a decision; no document, code or test changed. Host: 612 conversions each made twice at a fixed working memory under the device's limits, 0 differ. Pattern and the raster profiles identical at eight working memories; Crosshatch's strokes identical, its path not (blank paper crossed 2.2 to 6.7 times from least to most on five of six pictures); Lines identical inside a tier. Against what the documents promise: an outline in pieces loses its last piece when shorter than contour_min_length (4.9 of 758.5 pixels in one case), Sketch's irregularity changes, and 'batches of strokes' are not what follows the memory with Shortest joins.

## Environment

- revision: 8fb05dd
- recorded: 2026-12-07T04:50:29.762972+00:00 by agent-dev-20261206221508-00d719

## Notes

OBSERVED FACT, host only, no board. The existing little-memory test's own printout shows the Crosshatch look's blank paper at 24 / 13 / 6 KB: Pagoda 148 / 354 / 601 units, Cat 84 / 166 / 343, Celtic Knot 597 / 715 / 1,384, F-1 Jet 384 / 384 / 588. The decision needed and the options are in the work record (Escalation).

## Files

- `VER-000142/method.txt`: how each file was taken.
- `VER-000142/lab-summary.txt`, `lab.log`: per look or profile and picture,
  what is the same over eight working memories and what is not.
- `VER-000142/crosshatch-by-memory.txt`: the Crosshatch look's path by
  working memory.
- `VER-000142/lab-route.log`: the same strokes given to the route with other
  tile sizes, memories and ink cells.
- `VER-000142/lab-outline.log`: an outline whole and in pieces, by
  `contour_simplify` and `contour_min_length`.
- `VER-000142/join-little-memory.log`: the existing test's printout at 24,
  13 and 6 KB.
- `VER-000142/proposed-wording.txt`: a wording for SOT-IMG-004 under option
  (A). Not applied.
- `VER-000142/tools/`: the scratch test file and the summary script (not
  part of the sources).

No board was used. No test run of `scripts/run_tests.py` belongs to this
record: the request changed nothing but its own records.

