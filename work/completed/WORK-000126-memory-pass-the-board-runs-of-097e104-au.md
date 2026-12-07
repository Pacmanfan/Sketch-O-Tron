# WORK-000126: Memory pass: the board runs of 097e104 (audit 16.7 steps 3, 7 and 10b over Wi-Fi, the phone screen, the new looks) written into audit 16.9

**Test-Run:** 20261206T195323-3442901
**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-DIAG-001, SOT-PERF-001
**Evidence:** VER-000131

## Scope

Memory pass: the board runs of 097e104 (audit 16.7 steps 3, 7 and 10b over Wi-Fi, the phone screen, the new looks) written into audit 16.9

## Implementation

The coordinator ran the three steps over Wi-Fi that WORK-000123's run had missed, and two more
checks, on the real board with firmware 097e104 (2026-12-06, 19:27 to 19:33 local time; card in,
31 pictures, 19 jobs). This record writes those figures into the audit. No product code changes.

- `docs/audits/memory-pipeline-audit.md` 16.9, new part "The runs of 097e104 (WORK-000126)",
  every figure copied from the coordinator's logs (copies in the evidence directory):
  - `audit167-w-097e104.log` (`tmp/memtest/audit167w.py`, no restart before it; the PC joined the
    access point this time): step 3 (the status page held open for 61 s: free 62,552, largest
    45,044, `min` 44,252 at each of twelve readings; one status frame), step 7 (the upload and its
    Lines with the PC joined: `heap` after each, lowest free 15,144, failed allocations 0; `tasks`
    after it), step 10b (a download; `sd`: most at once 2), then `wifi off`.
  - `audit167-qr-097e104.log`: the simple mode's phone screen with the PC joining and leaving
    three times (`lvmem` and `heap` the same in every round).
  - `looksnew-097e104.log`: Pattern and Crosshatch on four pictures, then with the access point
    on (ten conversions, failed allocations 0, lowest free 14,736; `sot-process` 1,484 of 12,288
    never used at the lowest).
  - The Jobs screen restarted the board again on 097e104 (`tmp/crash-jobs/`,
    REQ-CRASH-20261206-002).
- The table of the steps' state: 3 and 7 covered, 10 covered after a download; open are step 4
  (a drawing), step 10 after a drawing and after a gallery copy on the touchscreen, and step 11
  for the Jobs screen and with a modal open.
- The proposals that waited for step 7's `tasks` (16.8 and 16.9): the radio's task used at most
  1,792 of 6,656 B and the web server's task 2,100 of 8,192 B. Both figures are written in;
  neither change is made here (a stack that is too small restarts the board: the owner's
  decision, then a board measurement). The receive buffers 3 -> 2 are not measured by `tasks`.

## Tests

- No test added: audit text only.
- t2 in a private tree (`build/req018-debug`, firmware in `build/req018-pio`), the affected
  scope of this request: run 20261206T195323-3442901, PASS (the unit and integration groups
  unchanged since run 20261206T190712-3090338, the firmware built).
- Two runs before it did not pass, neither through this change (audit text). Run
  20261206T194610-3361485: FAIL in one unit case that was in the shared working tree for a few
  minutes as another request's unfinished test (not in HEAD, not in the tree at the next run).
  Run 20261206T195213-3428213: BLOCKED, the integration binary counted as STALE because
  `cmake/lvgl.cmake` (another request's change) was newer than it and the build had no reason
  to link it again; linked again by hand in the private tree for the third run.

## Regression impact and documentation

- Documentation only (`docs/audits/memory-pipeline-audit.md` 16.8 and 16.9).
- The request stays open: see the request's resolution reason for what remains.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-DIAG-001, SOT-PERF-001 -> WORK-000126 -> evidence (pending)

## Transitions

- 2026-12-07T00:36:48.792770+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T00:55:32.898629+00:00 active -> completed by agent-dev-20261206185613-2a7eae
