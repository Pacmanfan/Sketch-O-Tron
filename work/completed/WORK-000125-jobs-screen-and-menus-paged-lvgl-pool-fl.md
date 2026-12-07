# WORK-000125: Jobs screen and menus paged; LVGL pool floor guard; device-pool host build

**Test-Run:** 20261206T200357-3556445
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-the-board-restarted-with-a-fat-req-crash-20261206-002.md
**Requirements:** SOT-UI-017, SOT-STO-003
**Decision:** ADR-000224
**Evidence:** VER-000133
**Test-Suites:** sot_simulator
**Investigation-Outcome:** FIX_IMPLEMENTED

## Scope

The board restarted when the full mode's Jobs screen was opened with 19
saved jobs (REQ-CRASH-20261206-002). Find the cause, make the Jobs screen
and every other list, menu and dialog safe at the stores' limits, add a
guard against a short LVGL pool on any screen, leave `LV_MEM_SIZE` as it is,
and reproduce the exhaustion on the host. The board is in use and was not
touched: no serial port, no flash.

## Investigation (docs/process/crash-investigation.md)

1. What was done: the console command `screen 8` (the full mode's Jobs
   screen) on the board, 19 jobs and 31 pictures stored.
2. Expected: the Jobs screen.
3. What happened: `Guru Meditation Error: Core 1 panic'ed (StoreProhibited)`
   and a restart.
4. Crash dump: none (the device has no core files; `log/dump/` is for the
   simulator).
5. Log: the serial text, `tmp/crash-jobs/audit167-b8bb25d.log` (b8bb25d) and
   `screencrash-jobs-097e104-a.log` (097e104, fresh boot, `screen 8` alone).
6. Stack trace: decoded by the coordinator against each firmware's ELF,
   `backtrace-decoded.txt` and `backtrace-097e104-decoded.txt`.
7. Reproducible: yes, on the board at the first try (coordinator), and on
   the host in a 32-bit build with the device's pool.
8. Code path: `Ui::buildJobs()` (`ui/cyd/ui.cpp`), then LVGL's first
   redraw of the screen.
9. Recent changes: none in the Jobs screen's list; it has made a row for
   every job since the first commit of the interface (6eb54da, 2026-11-24;
   `git log -S"for (const auto& j : jobs)" -- ui/cyd/ui.cpp`). The fault
   needs 19 saved jobs.
10. First broken boundary: `Ui::buildJobs()` took from LVGL's pool in
    proportion to the number of stored jobs, with no bound and no check.
11. Root cause: below.
12. Smallest correct fix: the list a page at a time. The menus have the
    same fault, and a guard was asked for, so the fix is wider (below).
13. Regression tests: below.

OBSERVED FACT (board, by the coordinator; not by this work):

* b8bb25d and 097e104: `screen 8` with 19 jobs -> `StoreProhibited`,
  EXCVADDR 0, the destination register of the copy 0; `lv_memcpy` <-
  `lv_draw_label` (`lv_draw_label.c:96`) <- `draw_main` (`lv_label.c:835`)
  <- `lv_label_event` <- `lv_obj_send_event` <- `lv_obj_redraw` <-
  `refr_obj` <- ... <- `lv_display_refr_timer` <- `lv_timer_handler` <-
  `loop()`. Before the command on 097e104: `lvmem total 26540 free 17824`.
* `lvmem` of 14 other screens at b8bb25d, system heap free 87,332, no
  failed allocation of the system heap.

OBSERVED FACT (host, this work):

* LVGL 9.2.2 `lv_draw_label.c:95-96`: `t->draw_dsc = lv_malloc(sizeof(*dsc));
  lv_memcpy(t->draw_dsc, dsc, sizeof(*dsc));` with no check between them.
* The simulator built 32-bit with `LV_MEM_SIZE` 28,672 gives, on the 14
  screens, the board's `lvmem` free figure plus 20 to 72 bytes (48 on
  eleven of them).
* In that build, before the fix, the Jobs screen takes about 1,180 bytes of
  the pool for each job (a button and three labels, 28 allocations): free
  20,676 with no job, 2,504 with 17, 1,432 with 18 (drawn; drawing took 596
  bytes more), 356 (304 in one piece) with 19, and with 19 the program
  stops with a segmentation fault in the chain above, frame for frame, in
  the first redraw. With 20 the build of the screen ends in LVGL's failure
  handler.
* A menu made a button for every choice (about 610 bytes each); the
  conversion profile menu with 34 profiles ended in LVGL's failure handler
  over the Convert screen.
* A menu's choice that opens a dialog did nothing (Jobs: Delete; Artwork:
  Rename, Delete): the menu was deleted after the choice was carried out,
  and `confirm()` / `textInput()` return while a dialog is open.

HYPOTHESIS (the coordinator's, before this work): LVGL's pool ran out.
Confirmed, with the place: not while the screen is built but in its first
redraw, because 19 rows leave less than a draw task's descriptor needs.

CONFIRMED ROOT CAUSE: `Ui::buildJobs()` made a row of four widgets for
every saved job in a scrolling list, so the screen's share of LVGL's pool
grew by about 1,180 bytes a job without bound (the store holds 64). With 19
jobs 356 bytes were left; LVGL's `lv_draw_label` does not check the
allocation of its draw descriptor and copied to address 0.
Confirmed by the reproduction in the 32-bit host build with the device's
pool (same call chain) and by the code path. Not confirmed on the board by
this work: the board's figure with 19 jobs (the screen cannot be read there
before it crashes); 308 bytes free is an estimate (the host's 356 less 48).

## Implementation

- `ui/cyd/ui.h`: `kUiPoolFloor` (4 KB), `kJobsPerPage` (3), `kMenuPerPage`
  (4), `uiPoolFree()`, `uiPoolGuard()`, `UiPoolShort`, `uiNew()`; the
  members of the paged menu, of the Jobs page and of the short-pool notice.
- `ui/cyd/ui.cpp`: the Jobs screen three jobs to a page with a page control
  and the number of jobs; `Ui::pager()`; menus four choices to a page, the
  choice and the page turn carried out by `tick()` after the menu is
  deleted (a choice can now open its dialog); a dialog's handlers released
  with it (`openModal`, `deleteModal`); every widget through `uiNew()`;
  `build()` catches `UiPoolShort` and shows `buildPoolShort()` (a notice
  with Back, logged once a screen); dialogs that do not fit are not opened
  (`modalRefused`); a message over the screen is left out when its own need
  is not free; the event trampoline catches `UiPoolShort` as the last line.
- `ui/cyd/ui_work.cpp`, `ui_settings.cpp`, `ui_kiosk.cpp`: direct LVGL
  create calls through `uiNew()`; the four-row lists use `Ui::pager()`; the
  QR code's first buffer and the log page's text are added to the check.
- `ui/cyd/ui_touchcal.cpp`: the calibration overlay through `uiNew()`; when
  it does not fit, the calibration ends and the one in use stays.
- `ui/cyd/lv_conf.h`, `CMakeLists.txt`, `cmake/lvgl.cmake`: the device-pool
  build (`-DSOT_DEVICE_POOL=ON`: 32-bit, `SOT_LVGL_DEVICE_POOL`, the
  device's `LV_MEM_SIZE` and layer buffer, no X11). `LV_MEM_SIZE` itself is
  unchanged.

## Tests

`tests/simulator/test_simulator.cpp`, five new cases:

- `sim_pool_jobs_list_is_paged_and_does_not_grow_with_the_number_of_jobs`
- `sim_pool_menus_are_paged_and_pick_the_right_entry_on_every_page`
- `sim_pool_every_screen_with_full_stores_keeps_the_floor_free`
- `sim_pool_short_gives_a_notice_instead_of_a_restart`
- `sim_pool_every_widget_is_made_through_the_guard`

Before the fix (the tests and the new `ui.h` against the old sources, 64-bit
build): the first three FAIL (64 rows and 270 widgets on the Jobs screen;
no page control in a menu, "Delete" opens nothing) and the fourth ends in
`LVGL assertion failed` (abort). After it: all pass, in the ordinary build
(the t2 run below) and, run by hand, in the 32-bit device-pool build, where
the third also checks the bytes: 69 states with every store at its limit,
the fullest (parameters with the keyboard) 9,024 bytes free in one piece,
high-water mark 17,288 of 25,684 (`docs/PERFORMANCE.md`).

The t2 run 20261206T200357-3556445 (private tree `build/crash002-debug`,
firmware in `build/crash002-pio`): PASS. sot_unit 257, sot_integration 96,
sot_simulator 43 (the five `sim_pool_` cases among them), sot_image_regression
cached from run 20261206T194305-3336611 (4), sot_web 28, sot_firmware (cyd),
the t0 audits. Two things about it:

- Its browser job runs `build/debug/sketch-o-tron-sim` whatever the build
  tree (the manifest's command), and that binary was built at 17:39,
  before this change. The same test by hand against
  `build/crash002-debug/sketch-o-tron-sim`: 28 checks passed.
- The run before it, 20261206T194305-3336611, was FAIL for reasons outside
  this request: a unit case of REQ-CHAT-20261206-006 that was not yet
  complete in the shared tree (its owner took it out again when asked), and
  the simulator suite STALE because that request's files under `examples/`
  were newer than the test binary. Nothing of this request was changed
  between the two runs; the simulator test binary was linked again.

An isolated tree (88ac385 plus only this request's files): integration 96,
simulator 43, image regression 4 and the browser test pass; of the 257 unit
cases `memory_line_drawings_go_through_an_access_point_cycle` fails in the
whole run (`test_memory.cpp:1058`) and passes alone. The unit test binary
links nothing this request changes, and in the shared tree the 257 pass.
Not investigated here (HYPOTHESIS: the test's heap model counts the longer
path of that tree).

Not in the tiered run: the device-pool build (it needs 32-bit libraries the
ordinary build does not; built here from unpacked packages in `tmp/`). In
it six other simulator cases fail, as documented: the simulator's workbench
shares the pool.

## Regression impact and documentation

- Every screen is built through the guard; the pool figures of the screens
  without a list of their own are unchanged (device-pool build, before and
  after). The Jobs screen and the menus look different (three jobs and a
  page control; four choices and a page control).
- Menu choices are carried out one tick later than before (after the menu
  is deleted).
- Firmware (`pio run -e cyd-i2c100`, private build directories): +4,300
  bytes of flash, static RAM unchanged (81,884).
- Documentation: `docs/requirements/sketch_o_tron.md` (SOT-UI-017 new,
  SOT-UI-002 test), `docs/decisions/ADR-000224-*`, `docs/PERFORMANCE.md`
  (the pool per screen), `docs/BUILD_AND_TEST.md` (the device-pool build),
  `docs/KNOWN_LIMITATIONS.md` (not verified on the board; LVGL itself
  unchanged), `docs/ARCHITECTURE.md` (the widget rule), `docs/manual/`
  (the Jobs screen's picture and caption, the notice in troubleshooting).
- Not run by this work: anything on the board. It was in use and outside
  this work's scope (no serial port, no flash); the coordinator checks the
  fixed firmware there. The fix is verified by the regression tests on the
  host only; what is left for the board, with the figures to expect, is in
  `docs/KNOWN_LIMITATIONS.md` ("Not verified") and in VER-000133.

## Traceability

REQ-CRASH-20261206-002 -> SOT-UI-017, SOT-STO-003 (ADR-000224) -> WORK-000125 -> VER-000133 (t2 run 20261206T200357-3556445)

## Transitions

- 2026-12-07T00:10:19.496908+00:00 created in active by agent-dev-20261206185616-dcb10d
- 2026-12-07T01:16:28.696657+00:00 active -> completed by agent-dev-20261206185616-dcb10d
