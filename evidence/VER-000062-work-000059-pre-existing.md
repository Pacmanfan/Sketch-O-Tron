# VER-000062: WORK-000059 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-NET-005, SOT-MECH-009
**Work:** WORK-000059
**Command:** `python3 scripts/run_tests.py --tier t2 --request requests/processing/2026-12-03-i-want-this-all-published-to-t-req-chat-20261203-008.md --build (all scope: .github/workflows/pages.yml is unmapped); site assembled as the workflow does into tmp/site and every relative link and anchor checked; landing page rendered in Chrome at 1280 and 390 px`
**Result:** EXPECTED / PRE-EXISTING. All suites PASS or CACHED (sot_unit, sot_integration, sot_simulator, sot_image_regression, sot_web, sot_electrical, audits) except scripts/unit: test_workers.Identity.test_no_machine_specific_paths and test_no_vendor_identity_outside_the_documented_exception, which scan the git-ignored local auto_ci_cd/ folder (as in REQ-CHAT-20261129-002, REQ-CHAT-20261128-002); not caused by this change. Earlier run 20261203T184907-1035408 also failed test_root_readme (README 84 > 80 lines, fixed) and a WebPanel timeout that passed in the re-run. Site: 118 files, 4.2 MB, 135 links, 0 broken.
**Test-Run:** 20261203T192455-1241589

## Environment

- revision: a9200c6
- recorded: 2026-12-04T04:02:20.450440+00:00 by agent-dev-20261201222232-192f06

## Notes

Owner waived the gate for these two pre-existing failures (2026-12-03, chat). Pages must be enabled once in the repository settings (Source: GitHub Actions); the deployment is verified after the push.
