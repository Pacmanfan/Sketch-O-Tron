# WORK-000101: Memory pass A: status written as text, motion queue in a fixed ring, crc32 table in flash, heap at each boot phase

**Test-Run:** 20261205T220303-2328596
**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Evidence:** VER-000104

## Scope

Memory pass A: status written as text, motion queue in a fixed ring, crc32 table in flash, heap at each boot phase

## Implementation

Owner's follow-up of 2026-12-06 on REQ-018 (full memory pass). Batch A: the
items that need no board figure and touch none of REQ-017's files.

- **Status as text** (`core/common/json.*`, `core/network/api.*`,
  `firmware/src/web_server.cpp`, `firmware/src/main.cpp`,
  `simulator/src/platform/http_server.cpp`). `JsonWriter` writes compact JSON
  straight into a string; numbers go through `jsonAppendNumber`, which
  `Json::dump()` now uses too, so both produce the same bytes.
  `Api::statusText()` writes the status document (job and position through
  `writeJob`/`writePosition`). It is used by the 4 Hz WebSocket push, the
  greeting of a new socket, `GET /status` (with `control.yours`) and the
  console. `statusJson()`, `jobJson()` and `positionJson()` are now that
  text parsed, so there is one implementation. Host: one status cost 15,744 B
  of heap at its peak as a tree, 1,736 B as text.
- **crc32 table in flash** (`core/common/util.cpp`): a `constexpr` table
  instead of a static array filled at first use. Static RAM 83,004 → 81,980 B.
- **Motion queue as a fixed ring** (`core/motion/motion_engine.h`): the
  `std::deque<Block>` became a 32-entry ring inside the engine with the same
  operations. Nothing is allocated while a drawing is fed (loop task) or run
  (motion task). Resident cost: 2,568 B in the engine against about 584 B
  for an idle deque; at a full queue the ring is about 0.5 KB smaller.
- **Heap after each boot step** (`firmware/src/main.cpp`): `boot heap:`
  lines (8-bit free, largest block, internal free) after the display, LittleFS,
  the card, the application object, `start()`, the API, the UI and the motion
  task.
- **Audit** `docs/audits/memory-pipeline-audit.md` §16: board baseline,
  static and dynamic inventory, sharing, items, board steps.

## Tests

- `api_status_text_is_the_status_tree_byte_for_byte` (new,
  `tests/integration/test_status_text.cpp`): the former tree builder is kept
  in the test as the reference. Text, `statusJson()` and `GET /status`
  (no session, the controlling session, another session) are compared byte
  for byte at start, with a notice that needs escaping, after selection,
  conversion, a saved and loaded job, control, origin, drawing, pause, stop,
  and with the access point on. It also measures the heap of one status.
- `motion_queue_feeds_and_runs_a_drawing_without_the_heap` (new): 200 moves
  fed and run with the heap capped at zero growth. It fails with the deque
  (checked) and passes with the ring.
- Existing: `crc32_matches_reference_vector`, all `motion_*`, `api_*`,
  `json_*`.
- Firmware: `pio run -e cyd-i2c100` builds; RAM 81,980 B, image 2,143,520 B.

## Regression impact and documentation

- The status text is identical (the test), so the browser, the simulator and
  the e2e test see no change. The ring keeps the queue's capacity and order.
- Documentation: SOT-STO-003 and SOT-DIAG-001 amended
  (`docs/requirements/sketch_o_tron.md`); audit §16.
- Built and tested in a private detached worktree (`tmp/req018-wt`, HEAD plus
  this request's registered files only), because the shared tree holds
  REQ-017's arena work in progress, which does not build yet.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-DIAG-001 -> WORK-000101 -> VER-000104 -> docs/audits/memory-pipeline-audit.md §16

## Transitions

- 2026-12-06T02:49:14.050798+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-06T03:07:04.366574+00:00 active -> completed by agent-dev-20261205143528-44238c: Batch A done: status as text, motion ring, crc32 in flash, boot heap lines; VER-000104, run 20261205T220303-2328596 PASS, gate PASS
