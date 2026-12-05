# VER-000097: WORK-000095 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-GAL-007, SOT-IMG-007, SOT-GAL-006
**Work:** WORK-000095
**Command:** `PLATFORMIO_BUILD_DIR=build/req017-pio python3 scripts/run_tests.py --tier t2 --request <R> --build-dir build/req017-debug --build (twice: 20261205T181226-1440788, 20261205T181730-1482349 after the regression binary was rebuilt over the new references); PLATFORMIO_BUILD_DIR=build/req017-pio pio run -e cyd-i2c100; SOT_UPDATE_REFERENCES=1 build/req017-debug/sot_image_regression regression_results; build/req017-release/sot-art-lab score-lines --jobs jobs{24,15,9,4}.tsv --paths paths<set> [--threads 1] [--exact-reference]; python3 paper.py [--centred] jobs<set>.tsv paths<set>; python3 tables.py; sot-art-lab export-samples; sketch-o-tron-sim bench --images tests/image_regression/images and the samples; photograph_split.cpp; SOT_MEMLAB=1 sot_unit_tests memory_line_drawing / memory_lab (SOT_MEMLAB_WORK per tier); python3 tools/gallery/build_gallery.py --lab build/req017-release/sot-art-lab (into tmp)`
**Result:** EXPECTED / PRE-EXISTING. Product suites PASS: sot_unit 211, sot_integration 77, sot_simulator 33 (run 1), sot_image_regression 4 (90 combinations, run 2; run 1 STALE: the references were newer than the binary), sot_web 24, sot_firmware/build, electrical, audits (both runs). scripts/unit FAIL at HEAD, not caused by this change: test_root_readme.test_it_exists_and_is_short (README.md 97 lines > 80, as in VER-000082 and VER-000096; selected because tools/ is claimed by no suite, scope all); in run 2 also test_agent_coordination WebPanel event stream timed out (scripts/ untouched here; it passed in run 1 and alone on rerun, after failing once alone: timing-dependent). pio cyd-i2c100: firmware.bin 2,151,792 of 2,621,440 B (82.1 %), 469,648 left. reference.tsv: only the 9 Lines rows changed, the converted-image hash of each unchanged (only the path moved). Accuracy of record on the 24 (mean, lowest, lowest precision/recall, paper mean/max): T1 92.36 84.8 0.945/0.842 25.5/75.7 cm; T2 92.27; T3 92.09; T4 91.85; T5 90.57 82.0 0.911/0.840 44.4/109.6 cm; prototype differences -0.49 -0.20 -0.09 +0.17 +1.46 explained (report 12.3).
**Test-Run:** 20261205T181226-1440788
**Test-Run:** 20261205T181730-1482349

## Environment

- revision: caba8f6
- recorded: 2026-12-05T23:23:20.432249+00:00 by agent-dev-20261205143522-fd5e1a

## Notes

Step 6 of ADR-000215 (report section 9). Measurements and scripts in this directory (tables.md is the source of report section 12 and of SOT-GAL-007). The completion gate cannot PASS while the pre-existing README test fails (scripts/unit reports only an exit code, so scripts/test_quarantine.json cannot name the case); asked the coordinator (MSG-cdf64f1a40) at step 5. The work record stays active until then; no waiver used.
