# WORK-000048: On-board motor-bus diagnostic (i2cdiag) for the V3 bring-up

**Test-Run:** 20261202T113317-3648181
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-02-the-mcp23017-has-power-confirm-req-chat-20261202-002.md
**Requirements:** SOT-ELEC-016, SOT-ELEC-017
**Evidence:** VER-000050

## Scope

Owner, 2026-12-02, after the flash (REQ-CHAT-20261202-001) showed no device on the motor bus:
"the MCP23017 has power - confirmed. The MCP23017 is held high", "the motors appear to be
locked - so there is a power to 1 or both phases", "I turned off the 12 supply", "enable was low
for the motor I checked".

- Locate the bus fault from the CYD's side.
- Tell the owner what the locked motors mean.

## Implementation

- **`firmware/src/esp_mcp.cpp`:** new console command `i2cdiag` (device code only).
  - It reads IO21 and IO22 against the ESP32's weak pull-down, then its weak pull-up:
    `pulled_up`, `no_pull_up` or `held_low`.
  - It scans at 400 kHz, at 100 kHz, and at 100 kHz with SDA and SCL exchanged.
  - It prints one `i2cdiag {json}` line with a verdict, and restores the bus with `bus.begin()`.
  - It refuses while motion, a pulse test or an enabled driver holds the bus (like `i2cscan`),
    and runs under the output's lock.
- **`esp_mcp.h`, `main.cpp`:** the command is listed in the console comment and help.
- **Docs:**
  - `hardware/electrical/v3/README.md`: bring-up status of 2026-12-02 (step 6 boots; steps 7
    and 8 fail), `i2cdiag` in step 7 and in section 11.
  - `docs/BUILD_AND_TEST.md`: the V3 console line.

**Results on the board (flashed with this build; 12 V off):**

- `i2cdiag`: SDA (IO21) pulldown 0, pullup 1, `no_pull_up`; SCL (IO22) `pulled_up`. Scans at
  400k, 100k and swapped: none. Verdict: SDA has no pull-up at the CYD.
- The owner measured, with nothing written to the expander:
  - expander power present and RESET high;
  - ENABLE low on one driver (expected high through R3 / R5).
- Diagnosis (hardware, BLOCKED / ENVIRONMENTAL):
  - The SDA wire from P3-1 does not reach a pulled-up SDA line: R1 is missing or not at
    3.3 V, or the wire is open or on the wrong pin.
  - The ENABLE pull-up (R3, and probably R5) is not effective, so the carriers' own pull-down
    enables the drivers at power-up.

## Tests

- `pio run -e cyd`: SUCCESS (flash 45.1 %, RAM 25.2 %). Uploaded; every region hash-verified.
  `devtool.py boot`: LittleFS mounted, ready.
- `i2cdiag`, `i2cscan` and `mcp` on the board: results above. After `i2cdiag` the bus is
  restored: `i2cscan` and `mcp` answer normally.
- `scripts/run_tests.py --tier t2`: PASS, 8 jobs, including sot_firmware/build and the V1-V3
  wiring checks.

## Regression impact and documentation

- Console only; nothing in core/ or the motion path changed. `i2cdiag` reconfigures the bus
  pins only while the output's lock is held and motion is idle.
- The owner rewires; then `i2cdiag` should read both lines `pulled_up` and `scan_400k` 0x20,
  and ENABLE should read high with the CYD on and the 12 V off. Motor tests continue at
  bring-up steps 8-11 (hardware/electrical/v3/README.md).

## Traceability

REQ-CHAT-20261202-002 -> SOT-ELEC-016, SOT-ELEC-017 -> WORK-000048 -> evidence (pending)

## Transitions

- 2026-12-02T16:26:38.831872+00:00 created in active by agent-dev-20261201222232-192f06
- 2026-12-02T16:34:21.126739+00:00 active -> completed by agent-dev-20261201222232-192f06
