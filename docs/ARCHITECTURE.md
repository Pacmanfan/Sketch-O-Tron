# Sketch-O-Tron — Architecture

**Requirements:** `docs/requirements/sketch_o_tron.md` · **Specification:** `docs/SOFTWARE_SPEC.md` · **Decision:** ADR-000204

Sketch-O-Tron draws pictures on an Etch A Sketch by turning its two knobs
with stepper motors. V1 is the complete software — touchscreen interface,
image conversion, path planning, job handling, motion control, browser
interface and a desktop simulator — with the motors behind an interface,
because the motor hardware has not been chosen yet.

## One core, three hosts

```text
                        +---------------------------+
                        |        core/  (C++17)     |   no ESP32, no LVGL, no OS calls
                        |  application  image       |
                        |  drawing      jobs        |
                        |  motion       position    |
                        |  storage      configuration|
                        |  network(API) diagnostics |
                        |  hal (interfaces only)    |
                        +-------------+-------------+
                                      |
          +---------------------------+---------------------------+
          |                           |                           |
  firmware/ (PlatformIO)      simulator/ (CMake)           tests/ (CMake)
  ESP32-2432S028R             desktop: X11 or headless     unit, integration,
  LittleFS, Wi-Fi AP,         host directory as storage,   simulator, image
  ESPAsyncWebServer           loopback HTTP + WebSocket    regression, web e2e
          |                           |
          +-------------+-------------+
                        |
                ui/cyd/ (LVGL)   the same touchscreen code on both
                ui/web/          the same browser files on both
```

The firmware and the simulator differ only in the platform objects they
hand to `Application` (`core/application/app.h`, `struct Platform`): file
system, clock, system information, network link, task runner, display. There
is no second, simplified implementation of anything for the simulator.

## Subsystems

| Subsystem (spec 4.1) | Where | Responsibility |
|---|---|---|
| Application Manager | `core/application/app.*` | Start-up sequence, the conversion workspace, job execution, manual control, control authority, settings application, notices. The single entry point for both user interfaces. |
| UI Manager | `ui/cyd/*` | LVGL screens. The simple (kiosk) mode the device starts in has Picture, From phone, Style, Draw, Start point and Drawing (`ui_kiosk.cpp`, looks from `core/image/looks.*`; ADR-000207). Full mode has main, artwork browser, detail, conversion, parameters, preparation, manual control, drawing, jobs, import, settings, diagnostics and the setup wizard. Both are presentations of the same `Application`. |
| Network Manager | `core/network/api.*` (router), `core/network/listen_keeper.*` (the page's server kept listening), `firmware/src/web_server.cpp`, `simulator/src/platform/http_server.cpp` (transports), `hal::INetworkLink` (access point) | Browser API and status push. The access point being on is not the page answering: the device's web server is started with every access point, its listen is asked on every pass of the main loop, a refused start is cleared and tried again and logged, and `NetworkLinkStatus::pageReady` tells the screens and the status document whether the address answers (SOT-NET-006, ADR-000228). |
| Image Processing Engine | `core/image/*` | Import/validation, framing, adjustments, threshold, Floyd-Steinberg, Bayer, halftone, stippling, edge detection, conversion settings and profiles. |
| Drawing Style Engine | `core/drawing/styles.*` | Marks to strokes: raster, connected path, outline, crosshatch, sketch, outline plus shading. |
| Path Planner and Optimizer | `core/drawing/planner.*`, `core/motion/profile.*` | Stroke ordering, simplification, joining into one continuous path, quantization, bounds, statistics, time estimate. |
| Shapes around the stylus | `core/drawing/shapes.*`, `Application::drawShape` | Circle, square, triangle, star and heart, computed point by point from their kind, size and chord tolerance (no point array), out from the centre along the radius line, around, and back. `Application` checks every point against the safe zone and the travel limits, then feeds the points to the motion queue from `tick()` as it feeds a job's path. A shape is a manual movement, not a job (ADR-000223). |
| Drawing Job Manager | `core/jobs/*`, `core/storage/library.*`, `Application` | Job format, validation, state machine, persistence, history, execution coordination. |
| Position Manager | `core/position/*` | Physical step counters, logical origin, validity, travel limits, coordinate conversion. |
| Motion Engine | `core/motion/motion_engine.*`, `sim_stepper.*` | Queued coordinated moves with look-ahead, trapezoidal speed, pause/resume/stop, step generation through `IStepperDriver`. |
| V3 motion output | `core/hal/mcp23017*`, `core/motion/step_executor.*`, `core/motion/mcp_stepper.*`, `firmware/src/esp_mcp.cpp` | The A4988 drivers through the MCP23017: register-level output with shadow latches, timed step queue played at absolute deadlines, the `IStepperDriver` that feeds it (ADR-000209). |
| Storage Manager | `core/storage/*` | `IFileSystem`, atomic and sealed writes, artwork library, jobs, history, capacity. |
| Diagnostics Manager | `core/diagnostics/logger.*`, `Api::diagnosticsJson` | In-memory structured log, status and diagnostics documents. |
| Configuration | `core/configuration/*` | Versioned settings and user profiles. |

`core/application/pipeline.*` is the conversion pipeline as one function
(artwork → framed image → conversion → strokes → planned path). The device,
the simulator, the command-line tools and the regression suite all call it.

## Dependency rules

* `core/` includes nothing outside `core/`, `third_party/stb` and
  `third_party/tjpgd` (image decoding; TJpgDec for baseline JPEG, ADR-000219). It has no Arduino, ESP-IDF, LVGL, POSIX or X11 include.
  Checked by invariant `core-portable`.
* `ui/cyd/` depends on `core/` and LVGL only. It never calls the motion
  engine's step functions or a stepper driver. Checked by invariant
  `ui-no-step-generation`.
* `ui/cyd/` makes every widget through `uiNew()` or the helpers that use it
  (`label`, `button`, `panel`, the kiosk's), never with a bare
  `lv_..._create`: the widgets live in LVGL's own 28 KB pool, which LVGL does
  not check when it draws, and `uiNew()` keeps 4 KB of it free
  (`kUiPoolFloor`). A screen, menu or dialog that would not leave them is
  replaced by a notice. No list makes more than a page of rows, whatever is
  stored (SOT-UI-017, ADR-000224; `sim_pool_*`, in bytes in the 32-bit
  device-pool build of `docs/BUILD_AND_TEST.md`).
* `core/network/api.*` reaches everything through `Application`; it has no
  file, socket or motor access of its own.
* Hardware is reached only through the interfaces in `core/hal/hal.h`.

## Execution contexts

| Context | Runs | Device | Simulator | Tests |
|---|---|---|---|---|
| Main loop | LVGL, UI, `Application::tick()`, and `Application::start()` (the library, the gallery's starters) | Arduino loop task, 16 KB stack (`SET_LOOP_TASK_STACK_SIZE` in `firmware/src/main.cpp`; the default 8 KB overflowed while an image was decoded at start, REQ-CHAT-20261205-014; the boot line prints what was never used) | main thread | the test |
| Motion | `Application::motionTick()` → `MotionEngine::advance()` — the only place steps are generated | dedicated FreeRTOS task, 1 ms period, higher priority | main loop, 1 ms slices (times the simulation speed) | the test, in simulated time |
| Step output (V3) | `StepExecutor::service()`: plays the steps `advance()` produced, at their deadlines, as MCP23017 writes | task `sot-step`, core 1, priority 5, woken by a hardware-timer alarm | not used (simulated motors); `motionbus` tool on a virtual clock | the test, on a virtual clock |
| Processing | `runConversionPipeline()` | FreeRTOS task created per conversion, low priority | worker thread | inline |
| Network | request parsing | async TCP task; enters the application under `appLock` | main loop (`HttpServer::poll`) | direct calls |

The processing worker owns its inputs and outputs (`Application::ProcessResult`)
and shares only two atomics and a `Progress` object with the main loop, which
adopts the result in `tick()`. The motion engine and the simulated driver
have their own locks; the position counters are atomics. On the device every
other entry into the application (HTTP, WebSocket, serial console) happens
under one mutex held by the main loop while it runs.

V3 keeps the engine and its 1 ms task. A buffered `IStepperDriver` takes each
step with the time it fell due, and the step task plays them out on absolute
deadlines 4 ms later (`docs/HARDWARE_ABSTRACTION.md`,
`hardware/electrical/v3/README.md`).

## Data flow of a drawing

```text
image file --decode/validate--> stored artwork (grey, <= 320 px; 160 px on the device)
   --frame + adjust--> working image --algorithm--> marks (mask / dots) + tone
   --style--> strokes --planner--> ONE path in drawing units, starting at (0,0)
   --serialize--> job file (SOTJ, checksummed) --validate--> motion queue
   --motion engine--> steps --> stepper driver --> position counters
        simulated motors (demonstration), or V3: timed events --> MCP23017 writes --> A4988 inputs
```

Coordinates: *working pixels* (float) inside the style engine, *drawing
units* (integers, X right, Y down, origin at the logical origin) in paths and
jobs, *steps* (per axis, signed, counted since start-up) in motion and
position. Units become steps through the machine profile's steps-per-unit,
which is explicitly marked uncalibrated until hardware exists.

## State and safety model

* **Position** is valid only while a logical origin is set. It is invalid
  after an emergency stop at speed, after a driver fault and after a change
  of scale or axis direction, and after a start unless it was restored.
  Setting an origin never changes the physical counters.
* **Saved position** (SOT-POS-003, ADR-000217, `core/position/position_record.*`).
  When the machine has come to rest (no drawing, motion idle, queue empty,
  `IStepperDriver::outputPending()` 0, then 1 s) `Application::tick` writes
  `/cfg/position` on the internal store: the stylus minus the origin in steps,
  a fingerprint of the machine profile and the state `idle`; before a move
  starts (`jog`, `goToOrigin`, `startDrawing`, `drawShape`) a saved `idle` record becomes
  `moving`; without an origin the file is removed. Writes happen only on
  those transitions. At start-up, after the profile is applied, the position
  is restored only from an `idle` record of the same profile that lies inside
  the travel limits and when no drawing was interrupted, through
  `PositionManager::restoreOrigin` (the logical origin is placed relative to
  the counters, which start at 0 and are never written); otherwise it stays
  invalid with the reason. `originSource()` (`set`, `restored`, `none`) is
  shown by the interfaces. Home (`goToOrigin`) is a plain move and never
  continues a job.
* **Jobs** follow the state machine in `core/jobs/job_state.*`. A job can be
  started only from *Ready*, which requires: a stored job that passes full
  validation, valid machine settings, initialized motion, a valid position,
  the stylus at the origin and the drawing inside the travel limits
  (`Application::startBlocker`).
* **Interruption**: a run marker is written when a drawing starts and
  removed when it ends. If it exists at start-up the job is recorded as
  interrupted, nothing moves and the position is not restored. There is no
  resume.
* **Control authority**: one controller at a time may issue motion commands.
  The touchscreen takes control by being used; a browser session must
  acquire it. Stop is accepted from anyone.
* **Memory**: large allocations are checked; an exhausted heap inside the
  standard containers is caught at the task boundaries (`core/common/guard.h`)
  and reported as "not enough memory" instead of resetting the device.

## Repository layout

```text
core/            portable core (see table above); core/common: status, JSON, CRC, RNG
ui/cyd/          LVGL touchscreen interface + lv_conf.h (shared by device and simulator)
ui/web/          browser interface (index.html, app.css, app.js)
firmware/        ESP32 build: src/, include/board.h, partitions.csv, embed_web.py, size_check.py,
                 flash_layout.py (size check, LittleFS move; tests/), devtool.py
simulator/       desktop simulator: src/, include/ (platform back ends, workbench, tools)
tests/           unit/ integration/ simulator/ image_regression/ web/ support/
examples/        sample artwork, conversion profiles, drawing jobs
third_party/stb/ pinned stb_image and stb_image_write
third_party/tjpgd/ TJpgDec R0.03 (baseline JPEG, grey output; README.md has its origin and licence)
hardware/        reference CAD and the backup of the board's original flash (not part of the build)
docs/            this documentation; docs/requirements, docs/decisions: process records
scripts/, tools/ the development-control framework (AGENTS.md), not product code
```

Deviations from the structure sketched in the specification, and why:

* `platformio.ini` lives at the repository root only (PlatformIO needs the
  project root to reach `core/` and `ui/`); there is no second one under
  `firmware/`.
* `firmware/data/` does not exist: the browser files are compiled into the
  firmware by `firmware/embed_web.py`, so there is no separate filesystem
  upload and a factory reset cannot remove the web interface.
* `core/common`, `core/hal`, `core/network` and `core/power` (interfaces in
  `hal.h`) were added; `scripts/` belongs to the development-control
  framework, so product tools live in `firmware/` and `simulator/`.
