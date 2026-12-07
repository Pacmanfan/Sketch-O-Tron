# WORK-000124: Sixteen original line-art pictures for the gallery: one-line classics, vehicles, landmarks, seasonal (stage 1)

**Status:** needs-review
**Type:** feature
**Request:** requests/processing/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-006.md
**Requirements:** SOT-GAL-008, SOT-GAL-001, SOT-DRAW-002
**Evidence:** VER-000134
**Test-Suites:** sot_unit
**Test-Run:** 20261206T205245-3879180

## Scope

Stage 1 of REQ-CHAT-20261206-006: the sixteen pictures of the four sets the owner chose
(One-line classics: house, maze, sailboat, lighthouse; Vehicles: steam locomotive,
vintage car, hot-air balloon, biplane; Landmarks: Eiffel Tower, Big Ben, Golden Gate
Bridge, Mount Fuji with a wave; Seasonal: snowflake, Christmas tree, jack-o'-lantern,
heart) drawn as new, original line art, added to the gallery (none a starter), measured
with the project's own tools, and shown to the owner as simulated sheets. Stage 2, the
swap of three starters (Fern, Profile and Full Moon leave the starter set, three new
pictures take their places), waits for the owner's pick: see "Waiting for the owner".

No firmware change: nothing under `core/`, `ui/` or `firmware/` is touched; the gallery
is data on the card (SOT-GAL-001, SOT-GAL-002).

## Implementation

- `examples/gallery/line_art/engine.py`, `engine_check.py`: the drawing engine. A
  picture is opaque shapes from back to front, outlines of several passes side by side
  (bold lines), hatching for tone; `build()` cuts the lines where they meet, refuses a
  picture whose parts no ink connects, and walks every line in a postman's tour from
  the corner of the area inside the margin. A second pass of a line goes exactly over
  the first; with `unicursal=True` (One-line classics) it is drawn beside it, so the
  stroke never goes back over itself.
- `examples/gallery/line_art/classics.py`, `vehicles.py`, `landmarks.py`,
  `seasonal.py`: the sixteen pictures, four a file, every shape written as code.
- `examples/gallery/make_line_art.py`: draws them (`svg/<id>.svg`, byte for byte the
  same on every run), measures them through the device's pipeline (`--measure`, into
  `svg/measures.tsv`), makes the owner's sheets (`--sheets`), and checks the committed
  drawings (`--check`, Python alone).
- `examples/gallery/svg/<id>.svg` (16): one file a picture, the gallery's picture and
  its line drawing at once (`data-sot-order="as-written"`, 519 x 348, at most 400
  points a shape, the line starting at the corner). 1.4 MB in all, the largest 142 KB.
- `examples/gallery/catalog.json`: four subjects after the ten (One-Line Classics,
  Vehicles, Landmarks, Seasonal) and the sixteen pictures in them; none a starter.
  `examples/gallery/svg/measures.tsv`: their sixteen rows.
  `examples/gallery/PROVENANCE.md`: where they come from.
- `tools/vectorize/vectorize.py`: `write_measures` replaces the rows of its own
  pictures and keeps every other row (it wrote only the pictures of its run, so a run
  for some pictures dropped the rest, and would now drop the line art's).
  `tools/gallery/build_gallery.py`: its texts name the second source of line drawings.
- The route was planned on the PC, so the device plans nothing for these pictures:
  the stylus goes from the origin to the corner of the area inside the margin (the
  device's own 27 units through the margin, as for every picture) and the picture
  starts there.

Limits checked before adding (none in the way, none raised): gallery 256 pictures
(55 now), 16 subjects (14 now), index line 1,024 bytes (longest 309), id 40 characters
(longest 19), 1,024 points a shape on the device (400 written), the library's 64
pictures (25 starters, unchanged). The device's own gallery reader
(`core/storage/gallery.*`) opens the rebuilt bundle with 55 pictures in 14 subjects and
loads every picture and thumbnail; the simulator's Gallery screen shows page 1 / 3.

Engine changes made after the pictures were reviewed, all sixteen drawn again and
looked at again: a jog between two rows of hatching longer than a short one must run
along the region's edge (no stray line across the rows); a row of hatching may end on
the ink of a bold outline.

## Figures

Owner's machine (559 x 388 units, edge safe zone 20), the device's own pipeline and
embedded limits. Accuracy, minutes, movements and length: `make_line_art.py --measure`
(`sot-art-lab score-svg`; accuracy = 100 x (0.6 F1 + 0.2 tone + 0.2 structure) as in
the look evaluation and SOT-GAL-007; precision and recall 1.000 for all). Blank paper
and bridges: the planner's own count in the join rule's report (`SOT_JOIN_REPORT`); the
independent measure of new line off the picture's lines is 0.0 units for each, and the
way in 0.0 units.

| Picture | Accuracy | Minutes | Movements | Line | Blank-paper joins | Bridges |
|---|---:|---:|---:|---:|---:|---:|
| house | 97.3 | 14.6 | 5545 | 12.7 m | 0 units | 0 |
| maze | 97.7 | 17.1 | 3491 | 14.6 m | 0 units | 0 |
| sailboat | 96.2 | 13.5 | 4532 | 12.8 m | 0 units | 0 |
| lighthouse | 97.6 | 14.6 | 4706 | 12.5 m | 0 units | 0 |
| steam-locomotive | 95.8 | 18.8 | 6585 | 15.7 m | 0 units | 0 |
| vintage-car | 96.0 | 16.8 | 4655 | 14.6 m | 0 units | 0 |
| hot-air-balloon | 96.5 | 15.2 | 4404 | 12.9 m | 0 units | 0 |
| biplane | 96.4 | 16.2 | 4676 | 14.1 m | 0 units | 0 |
| eiffel-tower | 95.6 | 13.8 | 3356 | 12.6 m | 0 units | 0 |
| big-ben | 95.4 | 14.9 | 4037 | 13.0 m | 0 units | 0 |
| golden-gate-bridge | 96.1 | 14.7 | 4492 | 13.1 m | 0 units | 0 |
| mount-fuji | 96.6 | 13.1 | 3694 | 12.3 m | 0 units | 0 |
| snowflake | 94.4 | 17.7 | 3773 | 16.2 m | 0 units | 0 |
| christmas-tree | 95.4 | 19.1 | 6373 | 15.1 m | 0 units | 0 |
| jack-o-lantern | 95.0 | 17.4 | 4667 | 15.3 m | 0 units | 0 |
| heart | 96.4 | 14.7 | 2859 | 14.6 m | 0 units | 0 |

What the accuracy does and does not say: the drawing is compared with the picture, and
here the picture is the drawing's own SVG, so precision and recall are 1.000 by
construction; the figure differs only by tone and structure. It shows that the device
draws the file faithfully, not that the picture is good. Whether a picture is good was
judged by eye on the simulated drawings (every one looked at, at twice the toy's size
and at about its own size).

## Tests

- `tests/unit/test_join_rule.cpp`:
  `join_rule_the_gallerys_own_line_art_is_one_line_inside_the_margin_in_10_to_25_minutes`
  (new): each of the sixteen through the device's pipeline under the embedded limits:
  converts, no point outside the margin, 0 bridges and 0 blank paper counted, no new
  line off the picture's own lines (at most 0.1 % of the path), no way in, 10 to 25
  minutes. `join_rule_blank_paper_of_every_look_is_measured` writes their rows
  (`line-art`) into the `SOT_JOIN_REPORT` file.
- `python3 examples/gallery/make_line_art.py --check`, registered as the suite
  `sot_gallery_line_art` (t1) in `scripts/test_manifest.json`: the committed files.
  `sot_unit` and `sot_integration` now name `examples/gallery/svg/**` as an input they
  read, so a changed drawing runs them again.
- Run `20261206T205245-3879180` (t2, scope all: 17 jobs, 15 run and 2 cached from the
  run before, PASS): sot_unit 259 cases, sot_integration 96, sot_simulator 43,
  sot_image_regression 4, sot_web 28, the firmware build, the line-art check, the
  script and audit suites. Two runs before it failed and are not linked:
  `20261206T203059-3699979` on `scripts/unit` (the provenance text named the coding
  assistant's vendor, which `test_no_vendor_identity_outside_the_documented_exception`
  forbids: reworded), and `20261206T204046-3779466` on a case of another request's
  unfinished, uncommitted test (`stack_budget_*`, REQ-CHAT-20261206-009), which passed
  once its owner had finished it.
- The shared source tree held another request's uncommitted changes under `core/`
  (REQ-CHAT-20261206-009) while these runs were made, so the binaries include them. The
  figures do not depend on them: in a clean copy of HEAD 1f7d8ff with only this
  work's files (`tmp/req006-clean`), the new test passes and `measures.tsv` and the
  line-art rows of the join report come out byte for byte the same. The integration,
  simulator and image regression programs pass there too; of the unit tests one case
  fails there, `memory_line_drawings_go_through_an_access_point_cycle`, and it fails
  the same way in a pure copy of HEAD without this work's files at a path of the same
  length (EXPECTED / PRE-EXISTING for this change; it passes in the repository's own
  directory; details in VER-000134).

## Regression impact and documentation

- The gallery has 55 pictures in 14 subjects: the Subjects list has three pages
  instead of two. The starters are unchanged (25), so a board that gets the new bundle
  adds nothing to its library by itself.
- `build_gallery.py` labels all sixteen **Advanced**: its difficulty rule measures the
  device's own conversions of the stored picture (the movements of its Lines look, the
  minutes of its Pattern look), not the picture's own drawing of 13 to 19 minutes. The
  rule is not changed here; whether a picture with its own drawing should be rated by
  that drawing is a question for the owner (below).
- The device rounds points to whole units and simplifies by half a unit: in the
  simulation a few long level lines come out one unit (0.26 mm) askew, and solid fills
  are solid only with level or upright rows (the pictures use those).
- Documentation: `docs/ART_GALLERY.md` (the section "Line art drawn for the toy" with
  the figures, counts and sizes), `docs/BUILD_AND_TEST.md` (the suite),
  `docs/IMAGE_PROCESSING.md` (as-written drawings), `examples/README.md`,
  `examples/gallery/PROVENANCE.md`, `tools/vectorize/README.md`; requirement
  SOT-GAL-008 (`docs/requirements/sketch_o_tron.md`, `requirements.txt`).
- The sheets are not committed (regenerable): `tmp/new-pictures/sheets/<id>.png`,
  `contact-sheet.png` and `figures.tsv`; the figures are also in the evidence record.
- Simulation only: the real toy has drawn none of the sixteen and no card was written.
  The board was not to be touched in this work (the owner's instruction), and copying
  the bundle to the card is the operator's step. Every figure here is the device's
  pipeline run on the host; how the pictures look on the real toy is still to be seen.
- The gate record of this work covers stage 1 only. Stage 2 changes the catalog and the
  documents: it needs its own test run, evidence and gate before the request completes.

## Escalation 2026-12-06

Reason: the owner picks the three new starters from the sheets. The request says that
Fern, Profile and Full Moon leave the starter set only after the owner has seen the
simulated sheets, so stage 1 stops here and nothing is a starter yet.

Evidence: VER-000134 (the figures of all sixteen, the test run, what else was checked);
the sheets `tmp/new-pictures/sheets/contact-sheet.png` (all sixteen) and
`tmp/new-pictures/sheets/<id>.png` (one each), not committed, made again with
`python3 examples/gallery/make_line_art.py --no-draw --sheets <folder> --joins <join report>`;
`docs/ART_GALLERY.md`, "Line art drawn for the toy".

**Question:** which three of the sixteen become default pictures (starters) in place of
Fern, Profile and Full Moon?

Suggested: **Steam Locomotive**, **Maze**, **Mount Fuji**: one from three different
sets, each read at once at the toy's size, and they differ in kind (a dark machine, a
puzzle to solve on the toy, a landscape). Close behind: Hot-Air Balloon, Heart,
Snowflake.

Also for the owner to decide, not blocking: (1) whether pictures that bring their own
drawing should show a difficulty from that drawing instead of **Advanced**; (2) whether
any picture should be drawn again (the weakest by eye: Lighthouse, whose sky of rays is
busy, and Big Ben, whose palace is a row of similar greys).

Stage 2 after the answer: in `examples/gallery/catalog.json`, `"starter": true` moves
from `fern`, `profile` and `full-moon` (which stay in the gallery) to the three picked
(SOT-GAL-005); `docs/ART_GALLERY.md` says so; the bundle is rebuilt, and the operator
copies it to the card. On a board that already has the 25 starters the three new ones
are added at the next start; Fern, Profile and Full Moon stay in its library until
deleted there (a starter is added once and never removed by the gallery).

## Traceability

REQ-CHAT-20261206-006 -> SOT-GAL-008, SOT-GAL-001, SOT-DRAW-002 -> WORK-000124 -> VER-000134

## Transitions

- 2026-12-07T00:04:49.850178+00:00 created in active by agent-dev-20261206185614-d8e775
- 2026-12-07T02:08:52.012947+00:00 active -> needs-review by agent-dev-20261206185614-d8e775: the owner picks the three new starters from the sheets
