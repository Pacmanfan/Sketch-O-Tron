# Sketch-O-Tron

**Website: [pacmanfan.github.io/Sketch-O-Tron](https://pacmanfan.github.io/Sketch-O-Tron/)**: the [user manual](https://pacmanfan.github.io/Sketch-O-Tron/manual/) and the [build guide](https://pacmanfan.github.io/Sketch-O-Tron/build/) (bill of materials, printing, wiring, assembly).

<p align="center"><img src="hardware/cad/exports/previews/assembly.png" width="640" alt="The Sketch-O-Tron attachment on an Etch A Sketch (CAD rendering)"></p>

Sketch-O-Tron turns an ordinary Etch A Sketch into a drawing robot. A printed attachment sits over the toy's two knobs; two stepper motors turn them through herringbone gears, and a 2.8-inch ESP32 touchscreen board (the "CYD", ESP32-2432S028R) converts a picture into a path the stylus can draw, shows that path, and drives the motors. Nothing on the toy is modified.

| Touchscreen | Path preview | Browser | Screw clamp |
|---|---|---|---|
| ![main screen](docs/images/cyd/main-ready.png) | ![planned path](docs/images/cyd/convert-path.png) | ![browser](docs/images/web/web-converter-path.png) | ![clamp](hardware/cad/exports/previews/clamp_section.png) |

More screenshots and CAD renderings: `docs/GALLERY.md`. The website is built from `docs/site/`, `docs/manual/` and `docs/build/` whenever they change on `master` (`docs/site/README.md`).

## Where it stands (2026-12-05)

* **It draws.** The first machine is built and drawing on the owner's Etch A Sketch: two A4988 drivers take every STEP and DIR from an MCP23017 on the CYD's I2C bus (V3, `hardware/electrical/v3/`), and the printed body, clamp screws, feet and knob gears are fitted. It is calibrated to a drawing area of 559 × 388 units with a 20-unit edge safe zone that every drawing keeps clear, so the stylus never scrapes the screen's edges; a rectangle along the safe zone at 120 units/s, the configured top speed, came out fast and accurate (`docs/PERFORMANCE.md`).
* **Software (V1, complete):** a touchscreen interface that starts in a simple Picture → Style → Draw mode (`docs/KIOSK.md`, full mode behind the gear); image conversion in six drawing styles (raster, connected path, outline, crosshatch, sketch, outline + shading) with a preview of the exact path; drawing jobs; motion control; a browser interface over the device's own open Wi-Fi, including sending a picture from a phone; artwork and jobs on a memory card; and a desktop simulator running the same code. An interrupted drawing is never resumed.
* **Still open:** backlash and millimetres per unit are not measured, the motor signals have not been seen on a logic analyzer, and the CAD model stays marked "concept" until the remaining toy measurements are taken (`hardware/cad/README.md`). The full list: `docs/KNOWN_LIMITATIONS.md`.
* **Built with** C++17, PlatformIO, Arduino and LVGL 9.2; CMake on Linux.

## Quick start

```sh
cmake -S . -B build/debug -G Ninja && cmake --build build/debug
build/debug/sketch-o-tron-sim --wifi      # touchscreen + virtual Etch A Sketch; browser UI on http://127.0.0.1:8080/
ctest --test-dir build/debug --output-on-failure
pio run                                          # the firmware builds (with the libraries the framework ships)
python3 firmware/sdk_build.py build --items accepted && python3 firmware/sdk_build.py upload
                                                 # the device's firmware, with the libraries named in
                                                 # firmware/device_libraries.txt, written to the board
                                                 # (docs/BUILD_AND_TEST.md). It restarts the board and
                                                 # refuses one that is in use (firmware/devtool.py busy).
```

Use: pick artwork, convert it, look at the path the stylus will really draw (including the lines that join separate parts), save the job, shake the Etch A Sketch to erase it, jog to the start, set the origin, draw.

## Documentation

| Document | Content |
|---|---|
| [User manual](https://pacmanfan.github.io/Sketch-O-Tron/manual/) (`docs/manual/`), [build guide](https://pacmanfan.github.io/Sketch-O-Tron/build/) (`docs/build/`) | using it, every screen, calibration, troubleshooting; building one |
| `docs/KIOSK.md`, `docs/ART_GALLERY.md`, `docs/GALLERY.md` | the simple mode; the built-in art gallery; screenshots and CAD renderings |
| `docs/ARCHITECTURE.md`, `docs/requirements/sketch_o_tron.md` | structure and safety model; the requirements and their tests |
| `docs/IMAGE_PROCESSING.md`, `docs/DRAWING_JOB_FORMAT.md`, `docs/API.md` | algorithms and styles, job files, browser API |
| `docs/HARDWARE_ABSTRACTION.md`, `docs/CYD_CONFIGURATION.md`, `docs/BUILD_AND_TEST.md` | hardware interfaces; the board and its variants; building, flashing, tests |
| `hardware/cad/README.md`, `hardware/electrical/v3/README.md` | the printable attachment; the electrical and motor-output architecture and its bring-up log (V3; V1 and V2 kept in `hardware/electrical/` for comparison) |
| `docs/PERFORMANCE.md`, `docs/KNOWN_LIMITATIONS.md` | measurements on the board and the machine; limits and what is not verified yet |

Status: verified by automated tests, on the board over its serial console, and by drawing on the owner's machine. Layout: `core/` portable core, `ui/cyd/` touchscreen, `ui/web/` browser, `firmware/`, `simulator/`, `tests/`, `hardware/`, `docs/`.

## Development process

The repository is developed with a development-control system for coding agents (`docs/README.md` is its canonical entry point, `AGENTS.md` the rules every agent follows, `CI_CD.md` the technical map):

* **Requests** are persistent records under `requests/`; **claims** give one agent a request and the paths it edits; **gated completion** needs a requirement, tests, evidence, documentation and a PASS of the gate.
* **Workers** are unattended agent sessions taking requests from the queue; **agent coordination** (`docs/process/agent-coordination.md`) is a roster, messages and panels: the web control panel, the terminal dashboard and the Qt control panel.

```bash
python3 scripts/devsys.py doctor      # environment, configuration, what is not configured
python3 scripts/devsys.py status      # workers, claims, inbox, processing, work by state
python3 scripts/create_request.py --source chat --text "what you want"
python3 scripts/devsys.py workers start     # needs an agent command in devsys.json
python3 scripts/msg.py panels               # where the panels are right now
python3 tools/panel/web_panel.py --open     # web control panel
python3 tools/panel/dash.py                 # terminal dashboard
tools/worker-panel                          # Qt control panel (needs PySide6)
```

License: to be determined.
