# VER-000042: WORK-000040 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-ELEC-007, SOT-ELEC-013, SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017, SOT-MOT-003, SOT-MOT-004, SOT-MOT-005, SOT-MOT-006, SOT-MOT-007, SOT-MOT-008, SOT-PROD-003, SOT-HAL-002
**Work:** WORK-000040
**Command:** `PATH=$HOME/.platformio/penv/bin:$PATH python3 scripts/run_tests.py --tier t2 --request requests/processing/2026-11-29-owner-2026-11-29-sketch-o-tron-req-chat-20261129-002.md --build (runs 20261129T120548-598815 and 20261129T121315-693185); build/debug/sketch-o-tron-sim motionbus --out tmp/mb-* --speed {90,120,250,500,750} --rate {1000,3000} [--overhead 100]; python3 hardware/electrical/v3/wiring.py check; HEAD worktree: sot_simulator_tests sim_kiosk_tapping x10`
**Result:** EXPECTED / PRE-EXISTING. Final run 20261129T121315-693185 (unit, integration and image regression unchanged since 20261129T120548-598815, where they PASSED): sot_unit 135 PASS (21 new mcp_/executor_ cases), sot_integration 55 PASS (12 new mcp_motion_/app_*mcp* cases including a whole drawing job through the MCP23017 backend with pin counts equal to the engine's position), sot_image_regression PASS, sot_web 17 PASS, sot_firmware build PASS (firmware.bin 1,951,440 bytes, +29,920), sot_electrical (V1) PASS, sot_electrical_v2 PASS, sot_electrical_v3 PASS (30 nets, firmware pins 16 of 16 agree, generated files current, self-test 9 of 9), audits PASS. Pre-existing, not caused by this work: scripts/unit's two failures from the git-ignored auto_ci_cd/ (test_workers.Identity, as in REQ-CHAT-20261128-002) and the flaky sim_kiosk_tapping_the_picture_cycles_the_looks rapid-tap check (FLAKY: passes alone; on the parent commit 247dea2 built in a separate worktree it failed 4 of 10 runs). Simulated (modeled bus, not hardware): 32 drawings at 90/120/250/500/750 units/s, no lost steps, peak bus 4.7-36.8 %, worst lateness 125-195 us.
**Test-Run:** 20261129T120548-598815
**Test-Run:** 20261129T121315-693185

## Environment

- revision: 247dea2
- recorded: 2026-11-29T17:18:08.280057+00:00 by agent-dev-20261123212513-b99e01

## Notes

Not run: anything on the device. The board was not connected (no /dev/ttyUSB*), and the V3 hardware (MCP23017, drivers, motors) is not built, so the device-timestamped timing (mcptest, firmware/mcp_check.py), the logic-analyzer waveforms, the safe start-up checks and the motor tests of hardware/electrical/v3/README.md section 10 are outstanding. The step-rate limit (1,000 events/s) is provisional, from the bus model.
