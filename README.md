# Sketch-O-Tron

Software for a self-contained machine that draws pictures on an Etch A
Sketch by turning its two knobs with stepper motors.

V1 is the complete software with the motors behind an interface: touchscreen
interface, image conversion, path planning, drawing jobs, motion control, an
optional browser interface over the device's own open Wi-Fi, and a desktop
simulator running the same code. The motor hardware is not selected yet;
until then the device runs with simulated motors (labelled as such) or with
motion unavailable. An interrupted drawing is never resumed.

Target: ESP32-2432S028R "CYD" (2.8-inch touchscreen), C++17, PlatformIO,
Arduino, LVGL 9.2. Desktop: CMake, Linux.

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
| `docs/ARCHITECTURE.md` | structure, subsystems, safety model |
| `docs/SOFTWARE_SPEC.md`, `docs/requirements/sketch_o_tron.md` | the V1 specification and the requirements with their tests |
| `docs/IMAGE_PROCESSING.md`, `docs/DRAWING_JOB_FORMAT.md`, `docs/API.md` | algorithms and styles, job files, browser API |
| `docs/HARDWARE_ABSTRACTION.md`, `docs/CYD_CONFIGURATION.md` | hardware interfaces, the board, what was verified |
| `docs/BUILD_AND_TEST.md`, `docs/PERFORMANCE.md` | building, flashing, tests, measurements on the real board |
| `hardware/cad/README.md`, `docs/PHYSICAL_DESIGN_SPEC.md`, `docs/PHYSICAL_DESIGN_SPEC_REV2.md`, `docs/PHYSICAL_DESIGN_SPEC_CLAMP.md`, `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md`, `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md` | the printable attachment (OpenSCAD, concept stage) and its specification |
| `docs/KNOWN_LIMITATIONS.md` | limits, unverified items, hardware information needed next |

Status: verified by automated tests and by a recorded run on the real board
over its serial console. The picture and touch response of the physical
display still have to be confirmed by a person, and no motors are connected.

Layout: `core/` portable core, `ui/cyd/` touchscreen, `ui/web/` browser,
`firmware/`, `simulator/`, `tests/`, `examples/`, `hardware/`, `docs/`.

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
