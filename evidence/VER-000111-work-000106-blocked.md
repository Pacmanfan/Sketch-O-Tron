# VER-000111: WORK-000106 verification

**Status:** BLOCKED
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Work:** WORK-000106
**Command:** `python3 scripts/run_tests.py --tier t2 --request requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md --build --build-dir build/req017-debug; tmp/req017/mb.sh sot_unit_tests sot_integration_tests sot_image_regression (HEAD plus the request's files) and the three binaries; pio run -e cyd-i2c100`
**Result:** t2 run 20261206T010642-3355219 FAIL: 13 of 15 groups PASS; sot_unit (drawing_the_way_in_walks_the_border_to_the_stroke_nearest_it, line_route_tile_goes_back_over_ink_and_crosses_blank_paper_only_on_its_bridges, line_route_draws_every_stroke_once_in_one_line_in_the_frame, svg_pipeline_on_the_device_limits_spills_and_draws_the_same) and sot_image_regression (regression_results_match_the_stored_references) BLOCKED / ENVIRONMENTAL: REQ-CHAT-20261206-001's join-rule work in progress in the shared tree. HEAD plus this change alone: sot_unit_tests 231/231, sot_integration_tests 86/86, sot_image_regression 4/4 PASS (direct runs). pio run -e cyd-i2c100 SUCCESS (RAM 81,724 B, flash 2,059,770 of 2,621,440 B).
**Test-Run:** 20261206T010642-3355219

## Environment

- revision: 8c8edf1
- recorded: 2026-12-06T06:13:50.846802+00:00 by agent-dev-20261205143522-fd5e1a

## Notes

Board figures not measured (the coordinator flashes and runs tmp/memtest/frag.py). Host model figures in docs/PERFORMANCE.md (2026-12-06 section).
