# Current Architecture

The current architecture of Sketch-O-Tron is described in
`docs/ARCHITECTURE.md` (structure, subsystems, execution contexts, safety
model, repository layout). The documents below cover one area each; together
they are the "current system explanation" layer of the authority chain in
`AGENTS.md` (below requirements, decisions and evidence).

| Document | Area |
|---|---|
| `docs/ARCHITECTURE.md` | overview, subsystem map, dependency rules |
| `docs/IMAGE_PROCESSING.md` | import, conversion algorithms, drawing styles, path planning |
| `docs/DRAWING_JOB_FORMAT.md` | job file format, validation, job state machine |
| `docs/API.md` | browser API (HTTP and WebSocket) |
| `docs/HARDWARE_ABSTRACTION.md` | hardware interfaces, stepper contract, motor integration |
| `docs/CYD_CONFIGURATION.md` | the ESP32-2432S028R board: pins, build flags, what was verified |
| `docs/BUILD_AND_TEST.md` | building, flashing, simulator, test suites |
| `docs/PERFORMANCE.md` | measurements on the desktop and on the board |
| `docs/KNOWN_LIMITATIONS.md` | limits, unverified items, deferred work |

The architecture audit (`./tools/audit`,
`docs/verification/architecture-audit.md`) checks that the paths these
documents name exist.
