# VER-000082: WORK-000080 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-STO-003, SOT-PERF-001
**Work:** WORK-000080
**Command:** `python3 scripts/run_tests.py --tier t2 --all --jobs 6 (clean worktree at 673fa25, build/debug of that worktree); host heap harness heap_baseline.cpp (malloc+new counted) on 4 samples x 17 algorithm/style pairs at the densest settings, device limits, 160 px/24 KB and 112 px/12 KB; decodeImage on 7 test files; SOT_MEMLAB=1 sot_unit_tests memory_lab; pio run -e cyd-i2c100 + xtensa size/nm`
**Result:** EXPECTED / PRE-EXISTING. Product suites all PASS (sot_unit 159, sot_integration 67, sot_simulator 31, sot_image_regression 4, sot_web 18, sot_firmware/build 1, electrical, audits). scripts/unit FAIL at HEAD, not caused by this change (documentation only): test_root_readme.test_it_exists_and_is_short (README.md is 97 lines > 80 since c208062) and test_agent_coordination.WebPanel event-stream timeout (passes alone: 5 tests OK; known flake, see VER-000062). Host baseline: pipeline peak 36.6-91.4 KB (mean 65.7) at 160 px, 27.4-58.2 KB (mean 38.5) at 112 px/12 KB work, 68/68 ok each; decode peaks 36.9-206.2 KB above the file. Firmware 673fa25 cyd-i2c100: static RAM 82,676 B, firmware.bin 2,009,616 of 2,097,152 B (95.8 %).
**Test-Run:** 20261205T135635-554372

## Environment

- revision: 673fa25
- recorded: 2026-12-05T19:04:37.352722+00:00 by agent-dev-20261205134800-fc89ad

## Notes

Phase 1 audit only (docs/audits/memory-pipeline-audit.md); no code changed. The board was not used (owner on the machine; REQ-016 flashes later); board figures in the audit are cited from earlier evidence. Harness source and outputs are kept in this evidence folder.
