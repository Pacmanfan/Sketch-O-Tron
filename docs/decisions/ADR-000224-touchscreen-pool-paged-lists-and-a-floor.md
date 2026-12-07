# ADR-000224: The touchscreen's pool: every list a page at a time, a floor checked while a screen is built, and a host build with the device's pool

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (touchscreen interface: LVGL's memory pool)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-UI-017 (new), SOT-STO-003
**Request:** REQ-CRASH-20261206-002

## Context

The board restarted with `StoreProhibited` when the console opened the full
mode's Jobs screen with 19 saved jobs (firmware b8bb25d, and again on
097e104 after a fresh boot with the one command `screen 8`): `lv_memcpy` to
address 0 <- `lv_draw_label` (`lv_draw_label.c:96`) <- the label's draw
event, in the screen's first redraw. LVGL 9.2.2 copies a draw descriptor
into memory from `lv_malloc` there without checking it.

The interface's widgets are allocated from LVGL's own pool (`LV_MEM_SIZE`,
28,672 bytes on the device, about 26.3 KB of it usable), apart from the
system heap. What was found:

* **The Jobs screen made a row for every saved job**, in a scrolling list:
  a button and three labels, 28 allocations and about 1,180 bytes of the
  pool a job. The list is limited only by the store (64 jobs). With 19 jobs
  the built screen left 356 bytes free and drawing it takes 596; with 20
  the screen cannot even be built.
* **Menus did the same**: a button for every choice. The conversion profile
  menu lists the 10 built-in and up to 24 user profiles, about 610 bytes
  each; with all 34 it ended in LVGL's failure handler over the Convert
  screen (from the slope it fails at about 22 choices: an estimate).
* **LVGL does not survive an empty pool.** A failed allocation while a
  widget is made ends in LVGL's assert handler (a restart with a message) or
  in a write through a null pointer; while a screen is drawn it is always
  the latter.
* **The figures could only be had from the board.** The simulator is a
  64-bit program with a 512 KB pool; its widgets are about 1.7 times as
  large, and the board was in use.
* **A menu's choice could not open a dialog.** The menu was deleted only
  after its choice had been carried out, and a dialog is not opened while
  one is open: "Delete" in a job's menu and "Rename" and "Delete" in an
  artwork's did nothing.

A 32-bit build of the simulator with the device's pool size reproduces the
board: on the 14 screens compared its `lvmem` free figure is the board's
within 72 bytes (48 bytes more than the board on eleven of them), and with
19 jobs it stops in the same call chain as the board, frame for frame.

## Decision

1. **No list grows with what is stored.** Every list of the touchscreen is
   shown a page at a time and only the page's rows are made: saved jobs
   three to a page (`kJobsPerPage`), the choices of a menu four to a page
   (`kMenuPerPage`), beside the lists that were already paged (settings,
   parameters, diagnostics: four rows; artwork: six; gallery: six subjects
   or four pictures). One page control (`Ui::pager`) serves the Jobs screen,
   the menus and the four-row lists. A menu is a page of at most four
   buttons, not a scrolling list; its choice and its page turns are carried
   out by `Ui::tick()` after the tap's event, the menu deleted first, so a
   choice may open a dialog of its own. A dialog's event handlers are
   released with the dialog, not when the screen is left.
2. **A floor, checked while a screen is built.** `kUiPoolFloor` (4 KB) of
   the pool stay free in one piece. Every widget of `ui/cyd/` is made
   through `uiNew()` (the helpers `label`, `button`, `panel`, the kiosk's,
   and what were direct LVGL create calls), which calls `uiPoolGuard()`
   first; when less than the floor is free it throws `UiPoolShort`.
   `Ui::build()` catches it, deletes the half-built screen and shows a
   notice with a way back (`buildPoolShort`), and logs the figure; the
   check is repeated once the screen is complete. A menu, dialog, keyboard
   or calibration overlay that does not fit is not opened and a message
   says so. A message over the screen (`toast`) is made inside the floor
   and is left out when less than its own need is free. When not even the
   notice fits (less than 2 KB free with the screen deleted), the interface
   calls LVGL's failure handler (`sot_lvgl_assert_failed`: a restart with
   its message on the device), which is where LVGL would end by itself.

   The floor is what a built screen may still need: drawing takes at most
   2,864 bytes beside the widgets (a scaled picture's line buffer of 2,560
   bytes and its draw task; 596 bytes on a screen without one) and a
   message over the screen 624 (figures of the device-pool build). What
   is made between two checks is one widget, below 1.5 KB; the two larger
   things (a QR code's first buffer of 2.5 KB and the log page's text of
   up to 1.6 KB) are added to the check that precedes them. The pool
   therefore never has less than 2.5 KB free while a screen is made.
3. **`LV_MEM_SIZE` stays 28 KB.** With every list paged and every store at
   its limit the fullest state (the parameter list with the keyboard over
   it) leaves 9.0 KB free in one piece, more than twice the floor, and the
   pool's high-water mark over all of them, drawing included, is 17.3 KB of
   25.7 KB (figures in `docs/PERFORMANCE.md`); nothing calls for a larger
   pool, which would cost the system heap byte for byte.
4. **A host build with the device's pool.** `-DSOT_DEVICE_POOL=ON` builds
   the simulator and its tests as a 32-bit program with the device's
   `LV_MEM_SIZE` and layer buffer (`SOT_LVGL_DEVICE_POOL` in `lv_conf.h`).
   The pool tests (`sim_pool_*`) then run against the real limit and print
   the figures the board's `lvmem` gives. It is built and run by hand
   (`docs/BUILD_AND_TEST.md`): it needs the compiler's 32-bit libraries,
   which the ordinary build does not, and is not a suite of the tiered
   runner. In the ordinary 64-bit build the same tests check what does not
   depend on the pointer size: that a screen's pool use and widget count
   do not grow with the stores, that every entry is reachable, that no
   state has more than 64 widgets, and that the guard gives the notice
   when the pool is made short. A fifth test reads the sources: no widget
   is made beside `uiNew()` except the root screen, the message and the
   notice.

## Alternatives considered

* **A larger pool.** Rejected: each further job needs 1.2 KB more, 64 jobs
  76 KB; no size the heap can give makes an unbounded list safe, and every
  byte comes out of the heap (lowest free heap 9 to 15 KB in the measured
  conversions and imports, `docs/PERFORMANCE.md`).
* **LVGL allocating from the system heap, or spilling into it when the pool
  is full** (`LV_STDLIB_CUSTOM`). Rejected: the interface's small blocks
  would land among the blocks a conversion and the radio need in one piece
  (REQ-CHAT-20261205-017, -018 were about keeping them out), and a failed
  allocation would still crash LVGL.
* **Patching LVGL** to check its draw allocations. Rejected: LVGL is a
  pinned dependency in the PlatformIO library cache and CMake's download,
  not in this repository; the unchecked calls are many (every draw task).
* **Checking the pool only after a screen is built.** Rejected as the only
  check: a screen that does not fit would crash while it is built. It is
  kept as the last check of a build.
* **A trial allocation of the floor instead of walking the pool**
  (`lv_malloc` and `lv_free` of 4 KB before each widget). Constant time,
  but every trial counts in the pool's high-water mark, which is the
  figure `lvmem` reports and the memory audits compare.
* **Keeping the scrolling lists and making only the visible rows.** More
  code than a page control, and a scroll position is harder to use on the
  resistive panel than two buttons; the other lists are paged already.
* **A cheaper row** (one label instead of a button and three). Lowers the
  slope, not the growth.

## Consequences

* The Jobs screen shows three jobs, a page control and the number of jobs
  instead of a scrolling list; menus with more than four choices have
  pages. The artwork menu's "Delete" and "Load Saved Job" are on its second
  page.
* "Delete" in a job's menu and "Rename" and "Delete" in an artwork's menu
  now open their dialog.
* The pool use of the screens that had no list of their own is unchanged
  (the same `lvmem` figures before and after in the device-pool build).
* A screen build calls `lv_mem_monitor` (a walk of the pool's blocks) once
  per widget: 1.7 microseconds a call on the development host with the
  parameter list's 404 blocks, about a tenth of that screen's build. On
  the board it is not measured; a few milliseconds a screen is an estimate.
* `UiPoolShort` is thrown only between this interface's own C++ frames,
  never through LVGL: `Ui::build()`, the dialogs and the calibration
  overlay catch it, and the event trampoline is the last line. `ui/cyd/`
  therefore needs C++ exceptions (the firmware and the host build have
  them; a build without them stops with an `#error`).
* LVGL's own unchecked allocations remain. The floor makes them succeed;
  it does not make them checked. Code that takes pool memory without the
  helpers (a long text set into an existing label) is covered only by the
  floor's margin.
* In the device-pool build six simulator tests fail: they use the Manual
  and settings screens with the simulator's workbench, whose own widgets
  take about 9 KB of the same pool (the device has no workbench), and
  those screens then give the short-pool notice. The others pass there,
  and with the workbench switched off all but one do (the one left tests
  the workbench).
* The device-pool build needs the compiler's 32-bit libraries
  (`g++-multilib`); without them the option fails at the first compile and
  the ordinary build is not affected.
