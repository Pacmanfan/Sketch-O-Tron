# Request: The conversion task's stack margin is thin in the Crosshatch look and has shrunk

**Request ID:** REQ-CHAT-20261206-009
**Source:** chat
**Type:** INVESTIGATION
**Priority:** NORMAL
**Created:** 2026-12-06T19:56:37-05:00
**Status:** completed
**Attachments:** - `tmp/memtest/looksnew-097e104.log`

## Original User Statement

> The conversion task's stack margin is thin in the Crosshatch look and has shrunk. Measured by the coordinator on the real ESP32-2432S028R, firmware 097e104, 2026-12-06 (tmp/memtest/looksnew-097e104.log; the touchscreen Crosshatch look's exact values: Portrait preset with hatch_angle 0, hatch_tone 60, hatch_layers 3, hatch_spacing 4; Wi-Fi off, one boot): the sot-process task's 'stack never used' was 1,888 of 12,288 bytes after Cat in Crosshatch and 1,484 of 12,288 after Pagoda in Crosshatch, and stayed 1,484 through Celtic Knot and F-1 Jet. At 88cbcf7 the same figure was 1,732 (Crosshatch at hatch_angle 45, hatch_tone 50). Pattern alone left 5,244 unused. So the Crosshatch conversion uses about 10.8 KB of a 12.3 KB stack, 248 bytes more than before the look's values changed in ccff5aa (the host probe predicted a change of 16-48 bytes). A stack overflow of this task restarts the device, as REQ-CRASH-20261206-001 showed. Wanted: find which call chain reaches that depth with the new values and why it grew by more than predicted; bring the margin to a safe figure (state what margin is safe and why) by reducing the stack use rather than by a larger stack if possible, because the 12 KB block must be free for every conversion and the heap is tight with Wi-Fi on; and add a check that fails when the margin on the host's stack probe falls below the chosen figure. No change of the looks' output.

## Classification

- Type: INVESTIGATION (reclassified 2026-12-06T19:56:46-05:00 from CRASH: PASS, override INVESTIGATION accepted (text alone suggests CRASH: reported fatal runtime failure: CRASH))
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PERFORMANCE (override)
  - final_type: CRASH
  - heuristic_type: CRASH (confidence high)
  - validation: CORRECTED
  - classifier_reason: reported fatal runtime failure: CRASH
  - correction_reason: No performance/resource problem described in the request text; corrected PERFORMANCE -> CRASH
  - evidence: 'CRASH' [head]

## Inferred Intent (agent interpretation — not user statement)

- Observed (the coordinator's board runs): the conversion task's stack (12,288 bytes) had 1,484 bytes never used after Crosshatch on Pagoda at 097e104, 1,732 at 88cbcf7; the host's stack probe had predicted a change of 16 to 48 bytes. No crash happened: this is an investigation of a thin margin, not a crash report (the intake's first classification was corrected to INVESTIGATION).
- Intent: find the chain of calls that is deepest in the Crosshatch look and name its frames; explain why the board's figure moved by 248 bytes and how far the host's probe is from the device; bring the margin to a safe figure by using less stack (not a larger stack), with the looks' output unchanged (image-regression references byte for byte, the no-lift join rule and the margin rule untouched); add a check that fails when the host probe's figure rises above a stated budget; check Lines, Pattern and the gallery's pictures against the same budget. The board is not touched: the board check is the coordinator's, with the figure to expect marked as an estimate.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: file, format, crash dump, reproducibility, logs
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (Inferred Intent)
- Requirement: SOT-STO-003 (extended), SOT-DRAW-002 (unchanged) in `docs/requirements/sketch_o_tron.md`
- Decision: ADR-000227
- Work: WORK-000129
- Evidence: VER-000135 (test run 20261206T210116-3907728)
- Open: the board's figure after the change (the coordinator's check)
