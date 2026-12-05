# WORK-000089: Phase 2.1: memory diagnostics on the console and in GET /diagnostics

**Test-Run:** 20261205T153344-900664
**Status:** completed
**Type:** maintenance
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-DIAG-001
**Evidence:** VER-000091
**Test-Suites:** sot_unit, sot_integration, sot_firmware

## Scope

Phase 2.1: memory diagnostics on the console and in GET /diagnostics

## Implementation

Audit §12 step 2.1. Done without `core/application/app.*` (the main
session's): the hooks go through `ResourceLimits`, the HAL and the motion
engine, which the application already passes on.

- `core/hal/hal.h`: `RuntimeDiagnostics` (internal RAM, failed allocations,
  `TaskStackInfo` list, the conversion task's runs and lowest unused stack,
  `StageHeapInfo` list) and `ISystem::runtime()`, by default not available
  (the simulator reports none; nothing is invented).
- `core/image/image.h` + `core/application/pipeline.cpp`:
  `ResourceLimits::stageMark(ctx, stage)` at the start of every stage
  (`frame`, `convert`, `strokes`, `plan`, `estimate`, `done`) and with
  nullptr when the conversion ends however it ends (a scope guard: errors,
  preview only, `std::bad_alloc`). `Application` copies the platform's
  limits into the job, so the firmware's hook reaches the pipeline.
- `core/motion/motion_engine.*`: `QueueStats` (`runs`, `lastRunLowWater`,
  `nearUnderruns`): the moves queued behind each starting move; the run's
  lowest, over starts after which more moves still arrived (the final drain
  does not count); a start with nothing behind it that more moves followed
  is a near underrun.
- `core/network/api.*`: `GET /diagnostics` `motion` gains `queue_capacity`,
  `queue_low_water`, `queue_runs`, `queue_near_underruns`; new `runtime`
  object (`Api::runtimeJson`).
- `firmware/src/esp_platform.*`: `EspSystem::begin()` registers
  `heap_caps_register_failed_alloc_callback` (count, last size);
  `runtime()` reads internal RAM and `uxTaskGetSystemState` (stack
  high-water in bytes, priority, core); `FreeRtosTaskRunner::entry` records
  `uxTaskGetStackHighWaterMark` before `vTaskDelete` and prints
  `sot-process: stack never used N of 12288 bytes`. Per-stage minimum:
  IDF 5.5's local minimum monitor is started once after `ready:` (its first
  start allocates and asserts on failure, so never at a stage boundary) and
  restarted at each stage mark, which resets the local minimum without
  allocating (read in the IDF source); the minimum since start is kept as the
  lowest of the local minima, so `min_free_heap` stays the lowest since
  start. At the end of a conversion the console prints
  `conversion heap (lowest free / largest block at the end): frame A/B ...`.
- `firmware/src/main.cpp`: console `tasks` (every task's unused stack,
  lowest first, and the conversion task's), `heap` with internal RAM,
  failed allocations and the last conversion's stages; the 60 s report and
  the API use the minimum since start; `p.limits.stageMark`.

firmware.bin (cyd-i2c100): 2,063,104 → **2,069,136 bytes** (+6,032),
552,304 bytes left; static RAM 82,740 → 82,900 bytes (+160).

## Tests

- `memory_conversion_stages_are_marked_for_the_platform_and_closed_on_every_exit`
  (new): the marks of a full conversion, of a preview (frame, convert, end)
  and of one that runs out of memory part-way (ends exactly once).
- `motion_queue_low_water_mark_ignores_the_final_drain_and_counts_near_underruns`
  (new): a feeder keeping 6–8 moves queued → low-water 4–7 (the drain to 0
  not counted), no near underrun; a late feeder → second run, low-water 0,
  near underruns ≥ 3.
- `api_diagnostics_are_retrievable` (extended), `api_diagnostics_report_the_device_runtime_figures`
  (new, the JSON of a filled `RuntimeDiagnostics`, `null` for an unpinned
  core and for the conversion task before its first run),
  `api_diagnostics_report_the_motion_queue_after_a_drawing` (new).
- The firmware code (FreeRTOS, IDF heap API) is compiled by `pio run`; it
  runs only on the board.

## Regression impact and documentation

- `GET /diagnostics` gains fields; none removed or renamed. The device's
  `min_free_heap` keeps its meaning (lowest since start).
- **Board measurement (main session), the audit's §6.5 baseline:** after
  `devtool.py boot`, run `tasks` and `heap`; with Wi-Fi off and on, convert
  the dense set (`devtool.py dense`) and read the `conversion heap` and
  `sot-process` lines; draw a job and read `GET /diagnostics` `motion`
  (`queue_low_water`, `queue_near_underruns`); record the figures in
  `docs/PERFORMANCE.md`.
- Documentation: `docs/API.md` §6.2, `docs/BUILD_AND_TEST.md` (console),
  `docs/HARDWARE_ABSTRACTION.md`, `docs/PERFORMANCE.md`, SOT-DIAG-001.

## Traceability

REQ-CHAT-20261205-018 -> SOT-DIAG-001 -> WORK-000089 -> VER-000091 -> core/hal/hal.h, core/application/pipeline.cpp, core/motion/motion_engine.*, core/network/api.*, firmware/src/esp_platform.*, firmware/src/main.cpp

## Transitions

- 2026-12-05T20:33:25.078153+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-05T20:34:59.855859+00:00 active -> completed by agent-dev-20261205143528-44238c: Step 2.1 delivered: tasks/heap console output, failed-allocation counter, conversion task high-water mark, per-stage lowest heap, motion queue low-water, all in GET /diagnostics; gate PASS on run 20261205T153344-900664. Board baseline pending (main session).
