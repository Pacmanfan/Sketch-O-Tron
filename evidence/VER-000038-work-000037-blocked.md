# VER-000038: WORK-000037 verification

**Status:** BLOCKED
**Requirements:** SOT-UI-010, SOT-UI-011, SOT-UI-012, SOT-UI-013, SOT-UI-014, SOT-UI-015, SOT-UI-016, SOT-UI-001, SOT-UI-008
**Work:** WORK-000037
**Command:** `python3 scripts/run_tests.py --tier t2 --request requests/processing/2026-11-28-owner-2026-11-28-i-want-kiosk--req-chat-20261128-004.md --build`
**Result:** t2 PASS (run 20261128T232228-2859123): structure, drift, doc integrity, invariants; sot_unit 113 cases; sot_integration 43; sot_simulator 24 (8 new sim_kiosk_*: power-on/wizard/preference routing, the full touch workflow, all eight looks and every control incl. rapid taps with background processing and the preview equal to the planned path, phone upload over real HTTP with Wi-Fi off before processing and on every exit, unlock/lock, touch geometry and text overflow on every kiosk screen and dialog, the checker's own failure, travel limits and an interrupted drawing); sot_image_regression 4 (references unchanged: no algorithm changed); sot_web 17; sot_firmware build PASS. Looks validated on the engine: sketch-o-tron-sim looks, 188 cases on the four samples at the device limits, no errors; findings in docs/ux/KIOSK_UX_AUDIT_SPEC.md section 5. Firmware: pio run SUCCESS, firmware.bin 1,920,960 bytes vs 1,885,216 at the parent commit (+35,744; 176,192 bytes of the application partition left), RAM 79,924 bytes. Simulator LVGL pool peak (64-bit host): full mode 37,920 B, simple mode 37,280 B. BLOCKED / ENVIRONMENTAL: device verification (startup, touch, panel layout, heap, LVGL pool, latency per look, Wi-Fi switching, upload) - the board (/dev/ttyUSB0, present at the start) disconnected before the upload; pio upload could not open the port and wrote nothing. Real motors: none integrated (REQ-AUTO-20261128-001); drawing verified with simulated motors only.
**Test-Run:** 20261128T232228-2859123

## Environment

- revision: 9db2ed0
- recorded: 2026-11-29T04:24:49.057353+00:00 by agent-dev-20261123212513-b99e01

## Notes

Screenshots of the touch-driven sessions (real simulator output): docs/images/kiosk/. Pending to complete the request: connect the board, pio run -t upload --upload-port /dev/ttyUSB0, firmware/devtool.py boot (storage: LittleFS mounted, ready:), then measure with the console (where, heap, lvmem, tap, hold, api GET /workspace) and record in docs/PERFORMANCE.md.
