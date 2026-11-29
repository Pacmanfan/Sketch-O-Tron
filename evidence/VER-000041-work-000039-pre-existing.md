# VER-000041: WORK-000039 verification

**Status:** PRE-EXISTING
**Requirements:** SOT-ELEC-001, SOT-ELEC-008, SOT-ELEC-009, SOT-ELEC-010, SOT-ELEC-011, SOT-ELEC-012
**Work:** WORK-000039
**Command:** `PATH=$HOME/.platformio/penv/bin:$PATH python3 scripts/run_tests.py --tier t2 --request requests/processing/2026-11-29-owner-2026-11-29-sketch-o-tron-req-chat-20261129-001.md --build; python3 hardware/electrical/v2/wiring.py check; python3 hardware/electrical/wiring.py check; V1 byte-identity script tmp/v2elec/v1_snapshot.py`
**Result:** EXPECTED / PRE-EXISTING. t2 run 20261129T110735-51375: sot_electrical_v2/wiring_v2 PASS (31 nets, 167 pins, 0 errors; generated files 6 of 6 current; self-test 10 of 10 broken designs rejected), sot_electrical/wiring PASS (V1, 0 errors), audits doc_integrity/invariants/drift PASS, devsys/structure PASS; scripts/unit FAIL with exactly the two pre-existing failures test_workers.Identity.test_no_machine_specific_paths and test_no_vendor_identity_outside_the_documented_exception, both caused by files under the git-ignored auto_ci_cd/ directory (the same failures recorded for REQ-CHAT-20261128-002 and REQ-CHAT-20261124-001); 376 of 378 script tests pass, 9 skipped. V1 generated outputs (wiring_diagram.svg, layout.svg, connections.md) byte-identical before and after moving the engine to wirelib.py (sha256 29fead18..., d5e9b7cf..., b082afa4...). A stale generated V2 file makes the check exit 1 (verified by hand).
**Test-Run:** 20261129T110735-51375

## Environment

- revision: 6983133
- recorded: 2026-11-29T16:13:11.737026+00:00 by agent-dev-20261123212513-b99e01

## Notes

No firmware, core or UI code changed, so no firmware build or device run applies; the board was not connected. A6 (motion controller) is a proposal awaiting the owner's approval; nothing of it is built. The two scripts/unit failures need the owner's decision already pending on REQ-CHAT-20261128-002: (A) waive or (B) move auto_ci_cd/ out of the repository.
