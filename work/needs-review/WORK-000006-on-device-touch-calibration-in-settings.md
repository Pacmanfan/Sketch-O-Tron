# WORK-000006: On-device touch calibration in Settings, Display

**Test-Run:** 20261124T200346-1097616
**Test-Run:** 20261124T200440-1100197
**Test-Run:** 20261124T195826-1082045
**Status:** needs-review
**Type:** feature
**Request:** requests/processing/2026-11-24-add-the-touch-calibration-to-t-req-chat-20261124-005.md
**Requirements:** SOT-UI-007
**Evidence:** VER-000006, VER-000007

## Scope

On-device touch calibration in Settings, Display

## Implementation

- (files changed, and why)

## Tests

- (tests added / updated; the scripts/run_tests.py run linked below as **Test-Run:**)

## Regression impact and documentation

- (what else this can affect; documentation updated)

## Escalation 2026-12-06

Reason: the ticket needs the owner at the board. After that it needs a new test run and this
record written. A gate waiver was offered to the owner on 2026-12-06 and not chosen (recorded in
REQ-CHAT-20261128-004).

1. **The owner's fingers on the screen.** The calibration has not been carried out by a person on
   the device (VER-000006: the simulator runs the whole procedure with a simulated panel; the
   firmware was flashed and reports "touchcal: built-in values"). To do on the board:
   Settings, Display, page 2, Touch calibration, Calibrate; press and hold the four crosses;
   "Keep calibration" within 10 seconds; then check that touches land where pressed, that
   `touchcal` on the console prints the stored values, and that they are still there after a
   restart (`docs/CYD_CONFIGURATION.md`, "Touch calibration"). The result goes into a new
   evidence record. If the owner says the check on the board is not wanted, that answer is
   recorded in the request instead.
2. **The linked failed run.** Run 20261124T195826-1082045 failed in `sot_web/browser` (the
   checks named "refusal" and "motion": a race in the test, fixed in `tests/web/e2e.mjs`,
   VER-000007). Since 2026-12-06 a later run can supersede it (ADR-000226, REQ-DEVOPS-019). The
   two linked passes of 2026-11-24 do not: they ran on the code of that day, and a claim that
   resumes the ticket starts with nothing registered. Needed:
   - the request claimed and its 17 code files registered again; run 20261124T200440-1100197
     lists them under `request_code_paths`. Read on 2026-12-06, another request has uncommitted
     work in two of them (`core/hal/hal.h`, `firmware/src/main.cpp`): wait for its commit, or the
     run tests that work too;
   - `scripts/run_tests.py --tier t2 --request <file> --no-cache --build` in a build tree of its
     own, PASS, with the ten groups of the failed run in it, among them `sot_web/browser` (run
     again, not cached) and `sot_firmware/build` (PlatformIO on the PATH);
   - that run linked in a new evidence record. The gate's warning will name "refusal" as a
     failed case the later run does not list: the passing check prints other words
     (VER-000007).
3. **This record.** Its Implementation, Tests and Regression sections are still the template
   text. They are written from the commit of 2026-11-24 before completion.

Evidence: VER-000006, VER-000007; the run records named above.

## Traceability

REQ-CHAT-20261124-005 -> SOT-UI-007 -> WORK-000006 -> evidence (pending)

## Transitions

- 2026-11-25T00:54:58.940524+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-12-07T04:34:06.142848+00:00 active -> needs-review by agent-dev-20261206225657-dc6526: Needs the owner at the board (the calibration has not been carried out by a person on the device), then a new full t2 run on the current code that supersedes the linked failed run (ADR-000226); the record's body is still to be written. See Escalation 2026-12-06 in the record.
