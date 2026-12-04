# Sketch-O-Tron

<p align="center"><img src="hardware/cad/exports/previews/assembly.png" width="640" alt="The Sketch-O-Tron attachment on an Etch A Sketch (CAD rendering)"></p>

Sketch-O-Tron turns an ordinary Etch A Sketch into a drawing robot. A
printed attachment sits over the toy's two knobs; two stepper motors turn
them through herringbone gears, and a 2.8-inch ESP32 touchscreen board (the
"CYD", ESP32-2432S028R) converts a picture into a path the stylus can draw,
shows that path, and drives the motors. Nothing on the toy is modified.

| Touchscreen | Path preview | Browser | Screw clamp |
|---|---|---|---|
| ![main screen](docs/images/cyd/main-ready.png) | ![planned path](docs/images/cyd/convert-path.png) | ![browser](docs/images/web/web-converter-path.png) | ![clamp](hardware/cad/exports/previews/clamp_section.png) |

More screenshots and CAD renderings: `docs/GALLERY.md`. **Read online:** the [user manual](https://pacmanfan.github.io/Sketch-O-Tron/manual/) and the [build guide](https://pacmanfan.github.io/Sketch-O-Tron/build/) (GitHub Pages, `docs/site/README.md`).

* **Software (V1, complete):** touchscreen interface (starts in a simple Picture → Style → Draw mode, `docs/KIOSK.md`;
  full mode behind the gear), image conversion, path planning, drawing jobs, motion control, an optional browser interface
  over the device's own open Wi-Fi, and a desktop simulator running the same
  code. V3 motors (`hardware/electrical/v3/`): both A4988 drivers take every STEP and DIR from an MCP23017
  on the CYD's I2C bus, driven by a firmware backend tested on the host, not yet on built hardware; until
  then the device runs with simulated motors (labelled). An interrupted drawing is never resumed.
* **Attachment (concept, being test-printed):** parametric OpenSCAD model in
  `hardware/cad/`: low body, all-gear drive, flush CYD, two printed clamps.
* **Built with** C++17, PlatformIO, Arduino and LVGL 9.2; CMake on Linux.

## Quick start

```sh
cmake -S . -B build/debug -G Ninja && cmake --build build/debug
build/debug/sketch-o-tron-sim --wifi      # touchscreen + virtual Etch A Sketch; browser UI on http://127.0.0.1:8080/
ctest --test-dir build/debug --output-on-failure
pio run -t upload --upload-port /dev/ttyUSB0     # firmware for the board
```

Use: pick artwork, convert it, look at the path the stylus will really draw
(including the lines that join separate parts), save the job, shake the
Etch A Sketch to erase it, jog to the start, set the origin, draw.

## Documentation

| Document | Content |
|---|---|
| `docs/ARCHITECTURE.md`, `docs/requirements/sketch_o_tron.md` | structure and safety model; the requirements and their tests |
| `docs/IMAGE_PROCESSING.md`, `docs/DRAWING_JOB_FORMAT.md`, `docs/API.md` | algorithms and styles, job files, browser API |
| `docs/HARDWARE_ABSTRACTION.md`, `docs/BUILD_AND_TEST.md` | hardware interfaces and the board; building, flashing, tests |
| `hardware/cad/README.md`, `hardware/electrical/v3/README.md` | the printable attachment; the electrical and motor-output architecture (V3; V1 and V2 kept in `hardware/electrical/` for comparison) |
| `docs/KNOWN_LIMITATIONS.md` | limits, unverified items, hardware still needed |

Status: verified by automated tests and on the real board over its serial
console; no motors are connected yet. Layout: `core/` portable core,
`ui/cyd/` touchscreen, `ui/web/` browser, `firmware/`, `simulator/`,
`tests/`, `hardware/`, `docs/`.

## Development process

The repository is developed with a development-control system for coding
agents (`docs/README.md` is its canonical entry point, `AGENTS.md` the rules
every agent follows, `CI_CD.md` the technical map):

* **Requests** are persistent records under `requests/`; **claims** give one
  agent a request and the paths it edits; **gated completion** needs a
  requirement, tests, evidence, documentation and a PASS of the gate.
* **Workers** are unattended agent sessions taking requests from the queue;
  **agent coordination** (`docs/process/agent-coordination.md`) is a roster,
  messages and panels: the web control panel, the terminal dashboard and
  the Qt control panel.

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
