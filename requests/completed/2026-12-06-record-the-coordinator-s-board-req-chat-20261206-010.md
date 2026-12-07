# Request: Record the coordinator's board verifications of 2026-12-06 in the project's reco

**Request ID:** REQ-CHAT-20261206-010
**Source:** chat
**Type:** DOCUMENTATION
**Priority:** NORMAL
**Created:** 2026-12-06T21:08:23-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Record the coordinator's board verifications of 2026-12-06 in the project's records (documentation only; the logs are in tmp/memtest/ and tmp/crash-jobs/ and must be copied into the evidence). All on the real ESP32-2432S028R with the card in, 31 pictures, 19 jobs. (1) REQ-CRASH-20261206-002 / WORK-000125, firmware 1f7d8ff: tmp/memtest/jobscheck-1f7d8ff.log: 'screen 8' shows the Jobs screen without a restart; lvmem free 16,008-16,016 of 26,356 on each full page, 18,176 on the last page (one job), 7 pages for 19 jobs; the Load/Delete menu free 13,532, the delete question 13,888, Cancel returns, 19 jobs afterwards; Jobs reached by 'tap 221 151' from the main screen: free 16,016; no restart, 0 failed allocations. Before the fix the same command restarted the board on b8bb25d and on 097e104 (tmp/crash-jobs/). (2) REQ-CHAT-20261206-005 / WORK-000122, firmware 097e104 and again 1f7d8ff: tmp/memtest/audit167-qr-097e104.log and audit167-qr-1f7d8ff-stock.log: the phone screen with this PC's Wi-Fi as the phone, three join/leave rounds: the board saw the station after 0.3 s and its leaving after 0.2-1.5 s; lvmem free 17,292 with nobody joined and 17,488 with one station, the same two values in every round; GET / over Wi-Fi 200; not checked: the display itself and a scan with a phone camera. (3) REQ-CHAT-20261205-003 / WORK-000118 (ccff5aa), firmware 097e104 and 1f7d8ff: tmp/memtest/looksnew-097e104.log and looksnew-1f7d8ff-stock.log: Pattern and Crosshatch with the touchscreen looks' exact values on Cat, Pagoda, Celtic Knot and F-1 Jet: every conversion ok, no restart, 0 failed allocations, conversion time 1.6-6.2 s by the board's own path_ms and stage figures, sot-process stack never used 1,484-1,500 of 12,288 at the lowest; not checked: a drawing in either look. (4) REQ-CHAT-20261206-002 / e694f8e (gallery refresh): the rebuilt gallery (104 files) was copied to the card from the PC and read back identical; the board's first start afterwards logged 'The line drawing of ... was replaced by the gallery's newer one' for the copies and reached ready: free heap 139,560, largest block 57,332 (tmp/memtest/gallery-refresh.log, partial: it begins after the first lines; boot log tmp/memtest/boot-097e104.log).

## Classification

- Type: DOCUMENTATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: DOCUMENTATION (override)
  - final_type: DOCUMENTATION
  - heuristic_type: CRASH (confidence high)
  - validation: PASS
  - classifier_reason: override DOCUMENTATION accepted (text alone suggests CRASH: reported fatal runtime failure: crash)
  - evidence: 'documentation' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate documentation per classification; derive requirement and verify.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-07T02:39:12.899747+00:00

> Follow-up from the coordinating session to the agent processing this request (2026-12-06, after f39efa7 was flashed), verbatim: "One more board verification for JOB B (REQ-CHAT-20261206-010), please add it to the same record: REQ-CHAT-20261206-009 / WORK-000129 / ADR-000227 (commit f39efa7, the conversion task's stack). The board now runs f39efa7 (stock libraries; flashed after a full backup; `devtool.py boot` clean). Log: tmp/memtest/looksnew-f39efa7.log (same script and pictures as looksnew-097e104.log and looksnew-1f7d8ff-stock.log; one boot, Wi-Fi off, then F-1 Jet with the access point on). My reading, verify against the log: `sot-process ... stack never used` 6,564 of 12,288 after Cat in Pattern (was 5,244), then 3,268 after Cat in Crosshatch and 3,268 at the lowest through all ten conversions (was 1,484 on 097e104 and 1,500 on 1f7d8ff). ADR-000227's floor is 2,048 and its estimate was 3.0-3.5 KB, so the floor is met with 1,220 bytes to spare. Movement counts are identical to the runs before the change (2,685 / 1,296 / 4,972 / 2,215 / 7,075 / 3,225 / 1,960 / 390 / 1,043 / 239), 0 failed allocations, no restart; lowest free heap 15,964 with Wi-Fi off and 7,152 during Crosshatch with the access point on (7,120 on 1f7d8ff, 14,736 on 097e104: I have not looked into that difference). WORK-000129's report says the measured figures belong in docs/PERFORMANCE.md (paragraph "Not measured yet: the board after ADR-000227") and replace the entry in docs/KNOWN_LIMITATIONS.md: do that as part of the record if the process lets a documentation request touch those lines; otherwise say what is needed. The sdkconfig candidate was built from 1f7d8ff, so its stack figure (1,852) predates this fix; note that in 16.10 too."


## Follow-up Context


## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000130
- Evidence: pending
