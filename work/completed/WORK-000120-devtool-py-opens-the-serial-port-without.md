# WORK-000120: devtool.py opens the serial port without restarting the board; a reset is explicit and refused while the board is in use; devtool.py busy before a flash

**Test-Run:** 20261206T131841-1909592
**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-06-firmware-devtool-py-restarts-t-req-chat-20261206-003.md
**Requirements:** SOT-DIAG-002, SOT-PROD-004
**Evidence:** VER-000125

## Scope

`firmware/devtool.py` restarted the board whenever it opened the serial port,
also with `Device(reset=False)`. On 2026-12-06 an "is the board idle?" check
before a flash ended the owner's drawing that way (job-0050, "interrupted",
never resumed).

Cause: `Device.__init__` set `dtr = False` and `rts = False` before `open()`.
Linux asserts both lines on the open; pyserial 3.5 then applies its settings
one after the other, DTR first (`serialposix.Serial.open()`:
`_update_dtr_state()`, then `_update_rts_state()`, each its own `TIOCMBIC`,
and the CH340's driver sends one request to the bridge per ioctl). Between
the two the lines are "DTR released, RTS asserted", the state in which the
ESP32's automatic reset circuit holds EN low.

In scope: every command that is not meant to reset connects without
restarting the board; a reset is an explicit action; `devtool.py busy` with an
exit code, for use before a flash; what a close does; a host test of the line
handling; the documents that describe flashing.

## Implementation

- `firmware/devtool.py`
  - `open_port()` opens with DTR and RTS both asserted, as the open itself
    leaves them, and presets neither. `import serial` moved into it, so the
    host test needs no pyserial.
  - `Device.reset()` is the only place that drives the lines: RTS asserted,
    DTR released for 0.15 s, DTR asserted. EN is low for the pulse and IO0
    stays high, from any starting state of the lines. `Device(reset=True)`
    calls it. `Device.close()` added.
  - `Device.restarted`: true when the boot ROM's line (`rst:0x`) is read in
    the 0.2 s after an open that asked for no reset.
  - `in_use(status)`, `ask_status()`, `busy()`: the `busy` command, exit code
    0 idle, 1 in use, 2 no answer. One `GET /status`, no restart.
  - `fresh()` / `fresh_or_exit()`: a checked restart for runs that need a
    fresh start. They ask the board first and raise `BoardInUse` / exit 3
    while it is in use or does not answer; `--force` skips the question.
  - `boot`, `bench` and `dense` use it. `dense` restarts the second time with
    `reset()` instead of closing and opening again.
  - `main(argv)` takes its arguments, for the test.
- `firmware/kiosk_check.py`, `firmware/mcp_check.py`: they opened with
  `Device()` and relied on the restart it caused (the kiosk walk expects the
  Picture screen; both record a fresh start's figures). The restart is now
  asked for and checked (`fresh_or_exit`, `--force`).
- `firmware/machine_test.py`: connects without a restart and no longer waits
  12 s for a start-up line.
- `tmp/memtest/audit167.py` (not committed): asks the board before its
  restart; 22 screens since ad3e101.

Decisions that go beyond the request's wording, for the coordinator to
reverse if unwanted:
- `bench` restarts the board. It never asked for a reset in code, but its
  "Min free heap" column is the minimum since start, and every recorded bench
  was taken after the restart the open caused. It now says so and asks first.
- The restarting commands refuse while the board is in use. `Device(reset=True)`
  and `Device.reset()` themselves do not ask: a script that calls them has
  asked for the restart.

## Tests

- New: `firmware/tests/test_devtool.py`, 16 tests, run by
  `firmware/build_check.py` (suite `sot_firmware`, tier t2) before the
  firmware build. `FakeSerial` changes the two lines in pyserial's and
  Linux's order and records every state; `Board` restarts and loses its RAM
  state whenever they pass through the reset state.
  - an open asserts both lines and nothing else; 8 opens and closes leave the
    board running with its RAM state;
  - the old settings restart the board in the model (CLOSED, OPEN, RESET,
    CLOSED), so the model shows the defect;
  - a reset is one pulse on DTR, 0.15 s, with RTS asserted; no boot-loader
    state from any of the four starting states;
  - a restart caused by an open is noticed and reported by `busy`;
  - `open_port()` with the real pyserial on a pseudo-terminal (the calls,
    not the lines: a pty has none);
  - no other script in `firmware/` opens the port or sets DTR/RTS;
  - what counts as in use; `busy`'s exit codes and its single line;
  - `cmd` and `api` leave a drawing board running; `boot`, `bench` and
    `dense` refuse while it is in use or silent, restart an idle board once,
    and `--force` restarts without asking.
- Mutations of a copy (`tmp/req003/mut`), each caught: the old presets
  (31 failures), the old RTS pulse (12), no question before a restart (15
  failures, 3 errors), a ready job counted as idle (5), `busy` restarting (5).
- The commands with the real pyserial against a pseudo-terminal playing the
  console (`tmp/req003/e2e_pty.py`): `busy` 0 / 1 / 2, `cmd`, `boot` refused
  with exit code 3.
- Not run: anything on the board. The coordinator verifies there (below).

## Regression impact and documentation

- A script that relied on the restart an open caused now has to ask for it
  (`fresh()` or `Device(reset=True)`). The three committed ones are changed;
  `tmp/` scripts that call `Device(reset=False)` now really leave the board
  running.
- `devtool.py boot` asks the board first: after a flash it waits for the
  board to finish starting (about 6 s) before it restarts it for the log.
- The firmware is not changed.
- Documents: `docs/BUILD_AND_TEST.md` ("Firmware": flashing restarts the
  board, `busy` first; "Serial console and device helper": the commands, the
  reset circuit, open and close, the measurement, the other programs, the
  test), `docs/CYD_CONFIGURATION.md` (checking a board; step 0 of the store's
  move), `docs/PERFORMANCE.md` and `docs/manual/index.html` (the machine
  tests no longer restart the board), `docs/build/index.html` (first
  power-up), `README.md` and `platformio.ini` (the upload command's comment).
  Requirement SOT-DIAG-002 and its manifest row are new.
- Not changed: `AGENTS.md` "Deployment" (protected). It says to flash only
  when the operator has made the board available; a line naming
  `devtool.py busy` there needs a process-change request.

## Verification on the board (for the coordinator; not run by this work)

With the board idle and something held in RAM only (a selected picture):
1. `~/.platformio/penv/bin/python firmware/devtool.py busy` several times:
   exit code 0, "first call" about 0.1 s each time, "no restart seen on
   open"; the selection is still there (`api GET /workspace`), and
   `api GET /diagnostics` shows `uptime_ms` growing across the opens.
2. `devtool.py cmd heap`, `devtool.py api GET /status`: the same.
3. `devtool.py boot`: one restart, the log ends with `ready:`; it must not
   stop in the boot loader ("waiting for download").
4. With a job prepared or drawing on the simulated motors: `busy` exits 1 and
   `devtool.py boot` prints NOT RESTARTED and exits 3.

## Traceability

REQ-CHAT-20261206-003 -> SOT-DIAG-002, SOT-PROD-004 -> WORK-000120 -> VER-000125

## Transitions

- 2026-12-06T18:05:24.686900+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T18:22:09.120492+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
