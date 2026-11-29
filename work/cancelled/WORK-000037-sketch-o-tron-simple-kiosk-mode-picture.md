# WORK-000037: Sketch-O-Tron simple (kiosk) mode: Picture, Style, Draw from power-on; full mode behind a 2 s gear hold

**Test-Run:** 20261128T232228-2859123
**Test-Run:** 20261128T234937-3156492
**Status:** cancelled
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-owner-2026-11-28-i-want-kiosk--req-chat-20261128-004.md
**Requirements:** SOT-UI-010, SOT-UI-011, SOT-UI-012, SOT-UI-013, SOT-UI-014, SOT-UI-015, SOT-UI-016, SOT-UI-001, SOT-UI-008
**Decision:** ADR-000207
**Evidence:** VER-000038, VER-000039
**Test-Suites:** sot_unit, sot_integration, sot_simulator, sot_image_regression, sot_web

## Scope

The owner asked for kiosk mode from power-on, with an unlock back to full
mode. The follow-up implementation prompt, `docs/KIOSK_IMPLEMENTATION_PROMPT.md`
(verbatim), adds:
* the owner-approved decisions;
* the corrections to the audit;
* data-driven looks;
* protected job retention;
* the simulator workflow and touch-geometry tests;
* the firmware build and device measurement.

The reconciled specification is `docs/ux/KIOSK_UX_AUDIT_SPEC.md`.

## Implementation

- New files:
  - `ui/cyd/ui_kiosk.cpp`: Picture, From phone, Style, Draw, Start point,
    Drawing; the stage strip; the unlock gear;
  - `core/image/looks.{h,cpp}`: the eight looks as data, `applyLook`,
    `findLook`, `lookStartChoices`;
  - `tests/unit/test_looks.cpp`.
- Changed:
  - `ui/cyd/ui.h`, `ui.cpp`: screens; boot routing; build, tick and notice
    handling for the kiosk; Wi-Fi cleanup when the upload screen is left;
    Main's "Simple mode" button; the header status block 104 → 100 px; the
    confirmation dialog with 154 × 46/48 buttons;
  - `ui_work.cpp`: live values of the kiosk screens;
  - `ui_settings.cpp`: the wizard finishes into the kiosk; System row
    "Start in simple mode";
  - `core/configuration/settings.*`: `SystemSettings.kiosk`, default on,
    with no version bump because missing keys keep defaults;
  - `core/storage/library.*`: the kiosk-managed job list in
    `/cfg/managed_jobs`;
  - `core/application/app.*`: `saveJob(…, JobSave::Kiosk)` retention
    (replace the picture's previous kiosk job, cap 24, make room oldest
    first, protected jobs never removed, report when only protected ones are
    left), `jobRemovableByKiosk`, `startBlocker(allowUnsavedPath)`,
    `lastImport()`;
  - `simulator/*`: `SimOptions::fullMode`, `Simulator::hold`, `--full`, the
    `looks` tool, the touch-driven kiosk screenshot session;
  - `firmware/src/main.cpp`: a `hold x y ms` console command beside `tap`,
    for checking the gear on the device;
  - `firmware/kiosk_check.py`: the board check;
  - `core/image/settings.cpp`: presets built one at a time (stack, see
    Tests).
- No change to:
  - conversion, drawing styles, planner, motion, HAL, position, calibration;
  - the job format or the API format;
  - the browser.
- Records:
  - SOT-UI-010..016 (new); SOT-UI-001 and 008 amended;
  - ADR-000207;
  - `docs/ux/KIOSK_UX_AUDIT_SPEC.md`, `docs/KIOSK.md`;
  - API settings row, ARCHITECTURE, BUILD_AND_TEST, GALLERY, README,
    docs/README, KNOWN_LIMITATIONS, PERFORMANCE;
  - the historical audit marked as such.

## Tests

- Unit:
  - `looks_*` (5): order, pairs, ranges, presets, framing round trip, a path
    for every look and extreme at the device limits;
  - `config_simple_mode_flag_defaults_on_round_trips_and_old_files_load`;
  - `storage_managed_job_list_persists_and_never_names_a_missing_job`.
- Integration: `app_kiosk_*` (4): replacement, protection of full-mode and
  favourite jobs, making room oldest first, the cap, a failed (interrupted)
  save, the unsaved-path readiness check.
- Simulator: `sim_kiosk_*` (8):
  - power-on, wizard and preference routing;
  - the full touch workflow;
  - all looks and controls, plus rapid taps with background processing;
  - phone upload over HTTP with Wi-Fi cleanup;
  - unlock and lock;
  - touch geometry and text overflow on every screen and dialog;
  - the checker can fail;
  - travel limits and an interrupted drawing.
- The existing simulator tests run in full mode (`SimOptions::fullMode`),
  unchanged.
- Looks validated on the engine: `sketch-o-tron-sim looks`, 188 cases on the
  four samples at the device limits, sheets and TSV in `docs/ux/looks/`.
- Firmware: `pio run` passes.
- Device verification on the owner's board, after it was reconnected, using
  `firmware/kiosk_check.py` (serial console `tap`/`hold`, `where`, `heap`,
  `lvmem`, API):
  - boot into the simple mode;
  - all screens, all looks with their device times, the controls, rapid
    taps;
  - a full drawing with simulated motors (70 s against a 73 s estimate),
    Draw again with Return to start, a confirmed stop;
  - the access point switching on and off;
  - the unlock gear and Simple mode;
  - round trips with no restart;
  - LVGL peak 13,884 B.

  Results are in `docs/PERFORMANCE.md`.
- Found on the device and fixed: a stack overflow in the loop task. The
  first use of the look table built all eight looks, and then all nine
  presets, as initializer lists on the stack, deep inside the Style build
  (decoded with `addr2line`). `looks()` and `builtinProfiles()` now build
  one entry at a time (same values and order;
  `core/image/settings.cpp`), and `Ui::begin()` builds the look table high
  in the stack. Re-checked on the board.
- Found on the device: with the card mounted, free heap stays under the
  low-memory threshold once Wi-Fi has been on, so conversions run at 112 px
  until a restart. Style now says "Less detail: memory is low." The
  threshold is unchanged (a separate, measured decision).

## Regression impact and documentation

- The device starts in the simple mode after this update (stored settings
  lack the key, so the default is on).
- Full-mode screens are unchanged except for the "Simple mode" button, the
  System row and the larger dialog buttons. The existing tests' tap
  coordinates still hold.
- Firmware +36,304 bytes (175,632 bytes of the application partition left).
- Image-regression references are unchanged.
- Printed parts invalidated: none.

## Traceability

REQ-CHAT-20261128-004 -> SOT-UI-010, SOT-UI-011, SOT-UI-012, SOT-UI-013, SOT-UI-014, SOT-UI-015, SOT-UI-016, SOT-UI-001, SOT-UI-008 -> WORK-000037 -> evidence (pending)

## Transitions

- 2026-11-29T04:22:20.864562+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-29T04:24:49.717758+00:00 active -> blocked by agent-dev-20261123212513-b99e01: Device verification required by the owner's definition of done (heap, LVGL pool, latency per look, Wi-Fi switching on the board) needs the board connected; it disconnected before the upload. Everything else is done and verified (t2 PASS).
- 2026-11-29T04:29:30.933609+00:00 blocked -> active by agent-dev-20261123212513-b99e01: Board connected: device verification resumes
- 2026-11-29T04:51:47.826685+00:00 active -> cancelled by agent-dev-20261123212513-b99e01: Superseded by WORK-000038. Its evidence VER-000038 recorded the device step as BLOCKED / ENVIRONMENTAL (board disconnected); that step was completed after the board was reconnected (VER-000039, device check passed). The completion gate has no way to retire a blocked record, so the verified work continues as WORK-000038 (Supersedes: WORK-000037). Nothing was rewritten.
