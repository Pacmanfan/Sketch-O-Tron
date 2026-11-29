# VER-000036: WORK-000035 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-ELEC-001, SOT-ELEC-002, SOT-ELEC-003, SOT-ELEC-004, SOT-ELEC-005, SOT-ELEC-006, SOT-ELEC-007, SOT-PROD-003, SOT-MECH-004
**Work:** WORK-000035
**Command:** `python3 scripts/run_tests.py --tier t2 --request requests/processing/2026-11-28-owner-2026-11-28-add-as-a-tick-req-chat-20261128-002.md`
**Result:** t0 PASS (structure, drift, doc integrity, invariants). sot_electrical/wiring PASS (wiring.py check: 27 nets, 125 pins, 18 deliberately free, 7 GPIOs of which 5 provisional, I2C 0x20, 0 errors; a mutation test of 7 deliberate faults - capacitor at a terminal block, orphaned expander ground, unwired pull-up, wire to a wrong pin, STEP from the expander, 12 V on VIN, IO0 assigned - caught every one). scripts/unit (selected because scripts/test_manifest.json changed): 376 of 378 pass; the 2 failures, test_workers.Identity.test_no_machine_specific_paths and test_no_vendor_identity_outside_the_documented_exception, are EXPECTED / PRE-EXISTING, ENVIRONMENTAL: both scan the untracked, git-ignored auto_ci_cd/ checkout (the framework distribution with its own runtime state, files dated 2026-11-14/15) that sits inside the repository; every hit is under auto_ci_cd/.agent/state/runtime/; no file of this change is among them, and VER-000002 recorded the same two failures on 2026-11-24. The suite reports exit status only, so scripts/test_quarantine.json cannot match the cases. Run classification: FAIL. Not run: pio run (no change under core/, ui/cyd/ or firmware/); no hardware was built or powered.
**Test-Run:** 20261128T214426-1850025

## Environment

- revision: 37fd52e
- recorded: 2026-11-29T02:49:52.348641+00:00 by agent-dev-20261123212513-b99e01

## Notes

Generated deliverables reviewed as rendered PNGs: hardware/electrical/wiring_diagram.png (schematic) and layout.png. root README test: python3 -m unittest scripts.tests.test_root_readme OK (79 lines). Manifest tests: python3 -m unittest scripts.tests.test_run_tests OK (42).
