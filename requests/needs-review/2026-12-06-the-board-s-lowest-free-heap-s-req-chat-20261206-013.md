# Request: The board's 'lowest free heap since start' figure (console heap: min; /diagnosti

**Request ID:** REQ-CHAT-20261206-013
**Source:** chat
**Type:** INVESTIGATION
**Priority:** LOW
**Created:** 2026-12-06T22:26:56-05:00
**Status:** needs-review
**Attachments:** - `tmp/apdip/apdip-f39efa7.log`
- `tmp/apdip/apdip-f39efa7-xfirst.log`

## Original User Statement

> The board's 'lowest free heap since start' figure (console heap: min; /diagnostics runtime min_free_heap) sometimes reads about 7.1 KB after a Crosshatch conversion with the access point on, although no stage of that conversion went below 16 KB. Measured by the coordinator on the real ESP32-2432S028R with firmware f39efa7 on 2026-12-06, F-1 Jet, nobody joined, converts only. (1) tmp/memtest/apdip.py, five fresh starts, access point on, Pattern then Crosshatch (tmp/apdip/apdip-f39efa7.log): in start 1 the figure went from 14,752 after Pattern to 7,156 after Crosshatch while that conversion's own stage figures were frame 24,304, convert 26,588, strokes 23,864, plan 16,040, done 24,416; in starts 2 to 5 it stayed at the Pattern conversion's plan-stage low (14,712 to 14,792). (2) The same with Crosshatch, Pattern, Crosshatch, six fresh starts (tmp/apdip/apdip-f39efa7-xfirst.log): in all 18 conversions the figure equals the lowest stage figure so far (16,708 to 16,812 after the first Crosshatch, 14,744 to 14,808 after Pattern) and never 7 KB. (3) Earlier the same value was read in tmp/memtest/looksnew-1f7d8ff-stock.log (7,120) and looksnew-f39efa7.log (7,152), both at Crosshatch with the access point on right after Pattern with the access point on, and not in looksnew-097e104.log (14,736) or looksnew-f39efa7-round.log (14,732): so it is not a difference between firmware versions, as VER-000137 and docs/audits/memory-pipeline-audit.md record it as open. In every case free heap after the conversion was 67.5 KB, 0 failed allocations, nothing refused. What is not known: whether free memory really is 7 KB for a moment outside the conversion's stages (before the first stage mark 'frame' or after the last, when one conversion follows another), or whether the figure only looks that low. Two readings of the code that would explain it, neither verified: firmware/src/esp_platform.cpp takes the figure from heap_caps_get_minimum_free_size, which Espressif documents as the sum of each heap region's own low-water mark, reached at different times, so it can be lower than free memory ever was at one moment; and restartLocalMinimum() folds whatever accumulated between the end of one conversion and the 'frame' mark of the next into the since-start figure. Wanted: find out which it is; make the time from the start of the conversion task to the first stage mark and from the last mark to the task's end visible in the stage figures (or show by measurement that nothing happens there); say in docs/PERFORMANCE.md and the memory audit what the 'min' figure can and cannot claim, and correct any statement in them that relies on it as a simultaneous low (the audit quotes 7,120, 10,452, 13,580, 14,568 this way); a board run with tmp/memtest/apdip.py by the coordinator confirms. No new standing allocation; diagnostics only unless a real 7 KB moment is found, in which case report it before changing behaviour.

## Classification

- Type: INVESTIGATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: LOW
- Source: chat
- classification:
  - proposed_type: INVESTIGATION (override)
  - final_type: INVESTIGATION
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: override INVESTIGATION accepted (text alone suggests BUG: request statement is framed as bug: failed, is not)
  - evidence: 'audits' [head]; 'audit' [head]; 'What is' [head]; 'explain' [body]; 'find out' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate investigation per classification; derive requirement and verify.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000140
- Evidence: pending
