# WORK-000047: Flash e6e064d to the CYD; V3 profile selected; first bus check on the built hardware

**Test-Run:** 20261202T111925-3492825
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-02-the-electronics-are-now-fairly-req-chat-20261202-001.md
**Requirements:** SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017
**Evidence:** VER-000049

## Scope

Owner, 2026-12-02: "the electronics are now fairly complete. Flash the board with the latest
firmware". Follow-up: "The settings icon is disabled. I built the device according to the latest
schematic - ensure it is configured that way in the firmware. I want to start running motor tests".

## Implementation

No repository code changed. On the board (ESP32-2432S028R, MAC 30:c9:22:39:1f:60, /dev/ttyUSB0):

- **Backup** of the whole 4 MB flash before writing:
  `hardware/backup/cyd-board-2026-12-02-before-e6e064d-flash-4MB.bin` (local, not in git, like
  the other backups). The board was running a build of Nov 28; its app partition differed from
  the new image.
- **Firmware** built from master `e6e064d` (`pio run -e cyd`, RAM 25.2 %, flash 45.0 %). No
  firmware source is newer than the image (last firmware commit 25b31d2, V3 half step).
  Uploaded with `pio run -e cyd -t upload --upload-port /dev/ttyUSB0`; every region hash-verified.
  LittleFS (settings, touch calibration) and the microSD card are kept.
- **Configured for the V3 schematic.**
  - The pin and bus definitions are compile-time. `hardware/electrical/v3/wiring.py check`:
    16 firmware pins agree, I2C 0x20 at 400 kHz, half step (`kStepDivision` 2), 0 errors.
  - The stored machine profile was "Demonstration (simulated motors)". Set through the serial
    API (`PUT /settings`) to "V3 hardware (A4988 via MCP23017)", driver `mcp23017`.
  - steps_per_unit stays 4 (placeholder), calibrated false: it counts half steps and needs
    the physical calibration (ADR-000210).
- **Settings icon.** In the simple mode it is the unlock gear, dim by design: it opens the full
  mode when held for 2 s (kUnlockHoldMs); a tap does nothing (SOT-UI-010..015). Explained to the
  owner; nothing changed.

## Tests

- `devtool.py boot`: `storage: LittleFS mounted`, `card: SDHC found`, `ready:` (free heap 153 KB).
- **FINDING: the MCP23017 does not answer.**
  - `i2cscan` on IO21/IO22: `none` (0x08-0x77). The bus is not held low.
  - With the V3 profile: `Motion unavailable: MCP23017 not found at 0x20`; `mcp` reports
    fault `not_detected`, driver `not_present`. No register was written; the drivers stay off
    through their pull-ups (SOT-ELEC-016).
  - Classified BLOCKED / ENVIRONMENTAL (hardware): the owner checks supply, RESET pull-up,
    SDA/SCL pull-ups and the P3 cable order.
- Two `i2cWrite ... ESP_ERR_INVALID_STATE` lines at 170 ms are the GT911 (capacitive touch)
  probe at 0x5D and 0x14 on a resistive board: expected, unrelated to the motor bus.
- `scripts/run_tests.py --tier t2`: linked below.

## Regression impact and documentation

- The board now runs the V3 firmware (REQ-CHAT-20261129-002, needs-review) for the first time.
- Restore: `esptool --port /dev/ttyUSB0 write-flash 0 hardware/backup/cyd-board-2026-12-02-before-e6e064d-flash-4MB.bin`.
- No documentation change: the flash and check procedures are in docs/BUILD_AND_TEST.md and
  firmware/mcp_check.py.
- Motor tests (mcp_check.py, then jogging) need the chip to answer first.

## Traceability

REQ-CHAT-20261202-001 -> SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017 -> WORK-000047 -> evidence (pending)

## Transitions

- 2026-12-02T16:19:11.289198+00:00 created in active by agent-dev-20261201222232-192f06
- 2026-12-02T16:19:41.327272+00:00 active -> completed by agent-dev-20261201222232-192f06
