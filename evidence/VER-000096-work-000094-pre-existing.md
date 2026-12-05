# VER-000096: WORK-000094 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-IMG-007, SOT-IMG-005, SOT-UI-012, SOT-GAL-003, SOT-JOB-001, SOT-CFG-001, SOT-STO-003
**Work:** WORK-000094
**Command:** `PLATFORMIO_BUILD_DIR=build/req017-pio python3 scripts/run_tests.py --tier t2 --request <R> --build-dir build/req017-debug --build (twice: 20261205T172356-1223248, 20261205T173805-1317101); ninja -C build/debug sketch-o-tron-sim (the browser suite runs build/debug); PLATFORMIO_BUILD_DIR=build/req017-pio pio run -e cyd-i2c100; SOT_UPDATE_REFERENCES=1 build/req017-debug/sot_image_regression regression_results; build/req017-release/sketch-o-tron-sim bench --images tests/image_regression/images; sot_simulator_tests sim_kiosk_tapping x10; node tests/web/e2e.mjs build/req017-debug/sketch-o-tron-sim`
**Result:** EXPECTED / PRE-EXISTING. Product suites PASS: sot_unit 208, sot_integration 77, sot_simulator 33 (run 1), sot_image_regression 4 (90 combinations), sot_web 24 checks (run 2, against build/debug rebuilt from this worktree; run 1's FAIL was the shared tree's old binary, the runner always uses build/debug), sot_firmware/build, electrical, audits. scripts/unit FAIL at HEAD, not caused by this change: scripts/tests/test_root_readme.py test_it_exists_and_is_short (README.md 97 lines > 80 since c208062/ed9de0f, as in VER-000082); selected because tools/art_lab/art_lab.cpp is claimed by no suite (scope all). pio cyd-i2c100: firmware.bin 2,150,992 of 2,621,440 B (82.1 %), 470,448 left; RAM 83,004 B static. Kiosk rapid-tap test 10/10 after the no-rebuild-under-a-finger fix. reference.tsv: 9 rows added (each picture with Lines), none changed.
**Test-Run:** 20261205T172356-1223248
**Test-Run:** 20261205T173805-1317101

## Environment

- revision: a292a52
- recorded: 2026-12-05T22:45:25.374695+00:00 by agent-dev-20261205143522-fd5e1a

## Notes

Step 5 of ADR-000215 (report section 9). The completion gate cannot PASS while the pre-existing README test fails (scripts/unit reports only an exit code, so scripts/test_quarantine.json cannot name the case); asked the coordinator (MSG-cdf64f1a40). The work record stays active until then; no waiver used. Host bench (Release, 9 regression pictures): Lines 14-154 ms at Tier 1, 14-114 ms at Tier 3 against Photograph 1-4 ms (docs/PERFORMANCE.md).
