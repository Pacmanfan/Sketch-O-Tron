# ADR-000204: Sketch-O-Tron V1 architecture: one portable core, shared UI, simulated motors behind an interface

**Status:** ACCEPTED
**Date:** 2026-11-23
**Type:** architecture
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-ARCH-001, SOT-ARCH-002, SOT-HAL-001, SOT-HAL-002, SOT-UI-009, SOT-PROD-003, SOT-PROD-004, SOT-STO-003
**Request:** REQ-CHAT-20261123-001

## Context

The V1 specification (`docs/SOFTWARE_SPEC.md`) asks for the complete software
of an automated Etch A Sketch drawing machine on an ESP32-2432S028R, a
desktop simulator that is a permanent part of the product, and no assumption
about motors, drivers or power hardware, which have not been selected.

## Decision

1. **A portable C++17 core (`core/`)** holds image processing, drawing
   styles, path planning, the job format and state machine, position
   management, the motion engine, storage, configuration, diagnostics, the
   application manager and the browser API router. It has no ESP32, Arduino,
   LVGL or OS dependency and is compiled unchanged into the firmware
   (PlatformIO), the simulator and the tests (CMake).
2. **One touchscreen implementation (`ui/cyd/`, LVGL 9.2)** is used by the
   device and the simulator; one set of browser files (`ui/web/`) is served
   by both. The simulator provides an X11 or in-memory display, a host
   directory as storage and a loopback HTTP/WebSocket server.
3. **`Application` is the only entry point** for both user interfaces. The
   browser API is a transport-independent router (`core/network/api.*`) that
   translates requests into the same calls the touchscreen makes.
4. **Hardware is behind `core/hal/hal.h`.** Motors are an `IStepperDriver`;
   V1 ships `SimStepperDriver` (simulator, on-device demonstration, clearly
   labelled) and `NullStepperDriver` ("no motor hardware"). No motor GPIO is
   assigned. Step generation exists only in `MotionEngine::advance()`, called
   from a dedicated motion context.
5. **The stylus never lifts.** A drawing is one continuous path in integer
   drawing units starting at the logical origin; joins between strokes are
   part of the path, of every preview and of every statistic.
6. **No resume.** A run marker detects an interrupted drawing; the job is
   marked interrupted, the position stays invalid, nothing moves.
7. **Memory discipline for a device without PSRAM.** Resource limits are part
   of the platform (`ResourceLimits`); long results are produced as streams
   (generated stroke sets, streamed job files); an exhausted heap is caught
   at the task boundaries and reported; with little free heap a conversion
   runs at a reduced, reported size.
8. **Dependencies:** LVGL 9.2.2, ESPAsyncWebServer 3.7.10, AsyncTCP 3.4.5 and
   the ESP32 platform archive are pinned; stb_image is vendored. JSON, the
   test framework, the HTTP server of the simulator and the BMP/job codecs
   are small in-tree implementations to keep the dependency set minimal.

## Deviations from the specification's suggested layout

`platformio.ini` exists only at the repository root; there is no
`firmware/data/` (the web files are embedded at build time); `core/common`,
`core/hal` and `core/network` were added; product tools live under
`firmware/` and `simulator/` because `scripts/` belongs to the
development-control framework. See `docs/ARCHITECTURE.md`.

## Consequences

* Everything except the physical display, touch panel and Wi-Fi radio can be
  tested on the desktop; the device run adds measurements, not new logic.
* Integrating real motors means one new `IStepperDriver` and, if needed, a
  different caller of `MotionEngine::advance()`
  (`docs/HARDWARE_ABSTRACTION.md`).
* The device's limits (160-pixel working images, 8,000 movements; less with
  Wi-Fi on) follow from measured memory and are documented in
  `docs/PERFORMANCE.md`.
