# WORK-000130: Board verifications of 2026-12-06 recorded: the Jobs screen, the phone screen's codes, Pattern and Crosshatch, the gallery refresh and the conversion task's stack, from the coordinator's logs

**Test-Run:** 20261206T214405-4087970
**Status:** completed
**Type:** DOCUMENTATION
**Request:** requests/processing/2026-12-06-record-the-coordinator-s-board-req-chat-20261206-010.md
**Requirements:** SOT-UI-017, SOT-UI-011, SOT-UI-012, SOT-GAL-005, SOT-STO-003
**Evidence:** VER-000137

## Scope

Five changes of the last two days were verified on the host only, or not on the board after
their fix, and their documents say so. The coordinating session has since run them on the real
ESP32-2432S028R (the card in, 31 pictures, 19 jobs) and listed its logs and figures in this
request, with one more in the request's follow-up (the conversion task's stack on f39efa7).
In scope: every figure checked against its log, an evidence record with copies of the logs,
and the documents that still said "not on the board" brought up to date. No code, no test and
no requirement changes. This session did not open the serial port and repeated no
measurement.

## Implementation

Each figure of the request was read in its log before it was written. Where the log says
something else, the log is what is recorded:

1. **The Jobs screen after its fix** (REQ-CRASH-20261206-002, WORK-000125, SOT-UI-017; firmware
   1f7d8ff; `jobscheck-1f7d8ff.log`). As the request says: `screen 8` shows the Jobs screen
   without a restart; LVGL's pool 16,008 to 16,016 bytes free of 26,356 on each of the six
   full pages, 18,176 of 26,580 on the seventh with one job; a job's menu 13,532, the delete
   question 13,888; Cancel goes back; 19 jobs before and after; opened by `tap 221 151` on the
   main screen 16,016; 0 failed allocations. Before the fix `screen 8` restarted the board on
   097e104 (`screencrash-jobs-097e104-a.log`) and the same screen in step 11 on b8bb25d
   (`audit167-b8bb25d.log`), both StoreProhibited.
2. **The phone screen's codes** (REQ-CHAT-20261206-005, WORK-000122, SOT-UI-011; firmware
   097e104 and 1f7d8ff; `audit167-qr-097e104.log`, `audit167-qr-1f7d8ff-stock.log`). Three joins
   and leaves each with the PC's Wi-Fi: pool 17,292 free with nobody joined and 17,488 with one
   station, every time, on both; leaving seen after 0.2 to 1.5 s. Two corrections to the
   request's reading: the station was seen after 0.2 to 0.3 s (0.2 once on 1f7d8ff), and
   **"GET / over Wi-Fi 200" holds for 097e104 only** (200, 1,936 bytes); on 1f7d8ff the same
   request got no answer (`000 0`). The same happened with the sdkconfig candidate of 1f7d8ff,
   and the page requests of the Wi-Fi runs on 1f7d8ff were answered; audit 16.10 has an
   explanation from the code as an estimate. Unexplained by a measurement, and recorded so.
3. **Pattern and Crosshatch with the looks' values** (REQ-CHAT-20261205-003, WORK-000118,
   SOT-UI-012; firmware 097e104, 1f7d8ff and, from the follow-up, f39efa7; `looksnew-*.log`).
   All thirty conversions ok, 0 failed allocations, no restart, the same movements in each
   run. The request's "1.6-6.2 s" is the script's time for a conversion on 097e104 (1.8 to 5.5
   s on 1f7d8ff, where one entry of 15.5 s is the script waiting); the board's own plan time
   (`path_ms`) is 0.4 to 2.2 s in Pattern and 0.6 to 4.9 s in Crosshatch. The task's stack
   never used at the lowest: 1,484 (097e104) and 1,500 (1f7d8ff), as the request says. The
   values were set through the board's API, not by touching the looks.
4. **The gallery refresh** (REQ-CHAT-20261206-002, e694f8e, SOT-GAL-005;
   `gallery-refresh.log`, `boot-097e104.log`). The log, which begins 16.3 s into the start,
   has 18 lines "The line drawing of ... was replaced by the gallery's newer one" (2,715,028
   to 5,563,065 bytes together), then `Ready: 31 artwork(s), 19 job(s)` after 44 s and
   `ready: free heap 139560, largest block 57332`, as the request says. It does not name its
   firmware (e694f8e is in every firmware flashed that day). The later starts
   (`boot-097e104.log`, `boot-f39efa7.log`) replace nothing and are ready after 7 s: the
   refresh ran once. That 104 files were copied to the card and read back identical is the
   coordinator's statement; no log of it was handed over.
5. **The conversion task's stack after ADR-000227** (REQ-CHAT-20261206-009, WORK-000129,
   SOT-STO-003; firmware f39efa7; `looksnew-f39efa7.log`). As the follow-up says: 6,564 of
   12,288 never used after Pattern on Cat (5,244 before), 3,268 after Crosshatch on Cat and at
   the lowest through all ten (1,484 and 1,500 before): 1,220 above the floor of 2,048.
   Lowest free heap 15,964 with Wi-Fi off and 7,152 with the access point on. More exactly
   than "3.0 to 3.5 KB": the ADR's estimates were 3,276 for Crosshatch on Pagoda, 3,680 on
   Cat and 6,860 for Pattern on Cat; the log has 3,676, 3,268 and 6,564.

Documents:

- `docs/KNOWN_LIMITATIONS.md`: the four entries that said what had not run on the board (the
  phone screen's codes, the Jobs screen, the looks, the conversion task's stack) now give
  what ran, with the figures, and what is still open.
- `docs/PERFORMANCE.md`: the board's rows in the join code's table (pool and heap with each
  code shown) and how they were taken; "On the board after the fix" in the section on LVGL's
  pool and the Jobs screen; four rows for f39efa7 in the stack table and the paragraph "The
  board after ADR-000227" in place of "Not measured yet".
- `docs/audits/memory-pipeline-audit.md` 16.10: the conversion task's stack figure of the
  sdkconfig round (1,852 on the candidate, 1,500 on the ordinary firmware) is from 1f7d8ff,
  before ADR-000227; a candidate built from f39efa7 has not run.
- `evidence/VER-000137-work-000130-pass.md` with the logs and the three scripts.

Left as they are: the completed work and evidence records of the five changes (what was
known then), the requirements, and ADR-000227 (its estimates stand as estimates; the
measured figures are in `docs/PERFORMANCE.md`, where WORK-000129 said they belong).

Open, seen while checking, for whoever owns it:

- The page request on the phone screen without an answer on 1f7d8ff (item 2).
- The lowest free heap in Crosshatch with the access point on: 14,736 on 097e104, 7,120 on
  1f7d8ff and 7,152 on f39efa7. The coordinator has not looked into it and neither has this
  work.
- A finger on the Jobs screen, a camera on the phone screen's codes, a drawing in either look.

## Tests

- No test added: documents and evidence only.
- t2 for this request: the process and documentation audits; the run is linked as
  **Test-Run:**.
**Test-Run:** 20261206T214405-4087970
- The board's measurements are the coordinating session's.

## Regression impact and documentation

- None on behaviour. Three documents changed, listed above.

## Traceability

REQ-CHAT-20261206-010 -> SOT-UI-017, SOT-UI-011, SOT-UI-012, SOT-GAL-005, SOT-STO-003 -> WORK-000130 -> VER-000137

## Transitions

- 2026-12-07T02:39:18.344634+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T02:44:47.940394+00:00 active -> completed by agent-dev-20261206185613-2a7eae
