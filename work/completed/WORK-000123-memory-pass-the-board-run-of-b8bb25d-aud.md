# WORK-000123: Memory pass: the board run of b8bb25d (audit 16.7 steps 1, 2, 5, 6, 8, 9, 10, 11) written into audit 16.9; the steps over Wi-Fi and the Jobs screen's figure still open

**Test-Run:** 20261206T190712-3090338
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-DIAG-001, SOT-PERF-001
**Evidence:** VER-000130

## Scope

Memory pass: the board run of b8bb25d (audit 16.7 steps 1, 2, 5, 6, 8, 9, 10, 11) written into audit 16.9; the steps over Wi-Fi and the Jobs screen's figure still open

## Implementation

The needs-review reason of REQ-CHAT-20261205-018 (2026-12-06T17:09) waited for board figures: the
steps of audit 16.7 that the runs of 44e3399 to 88cbcf7 had left open. The coordinator ran
`tmp/memtest/audit167.py b8bb25d` on the real board on 2026-12-06, 17:10 to 17:17 local time (card
in, 31 pictures, 19 jobs). This record writes that log's figures into the audit. Only the document
changes; the board was not opened by this work.

- `docs/audits/memory-pipeline-audit.md` 16.9: a new part "The run of b8bb25d" with how the figures
  were taken and each step's figures as the log has them: every `boot heap:` line and `ready:`
  (steps 1 and 5), `heap` and `tasks` at idle (2 and 5), `sd` before and after (10a), `wifi on` with
  its `wifi heap:` lines, `heap` and `tasks` (6), `wifi off` (8), three more access point cycles
  (9), `lvmem` after every screen (11), the card and the heap at the end (10c). Differences are
  marked as computed. A table gives the state of every step after both rounds of runs.
- What the run did not do is stated before the figures:
  - The PC never joined the board's access point (`nmcli`: no network with that SSID). Steps 3 (the
    status page held open), 7 (upload and Lines, then `tasks`) and 10b (a browser download) ran
    against nothing although the script ended with exit code 0. Their lines in the log are readings
    of an access point at rest and are not recorded as those steps' figures.
  - In step 11 the board panicked after `screen 8` (Jobs) and restarted (REQ-CRASH-20261206-002).
    Jobs and Import have no `lvmem`; `max_used`, every `min` and the card's counters after that
    point belong to the new start. Import alone, shown later by the coordinator, is recorded as
    such.
  - Step 4 (a drawing) and the gallery copy on the touchscreen are operator steps and were not run.
- The gallery refresh at start-up (`tmp/memtest/gallery-refresh.log`, partial): 18 line drawings
  replaced, then the same `ready:` figures as an ordinary start. Recorded as its own measurement,
  not as step 10's gallery copy.
- The proposals (16.8 and its status table in 16.9):
  - LVGL pool: contradicted by the Jobs crash, not to be done.
  - Project sdkconfig: the owner's decision of 2026-12-06, REQ-CHAT-20261206-007.
  - Card file slots 3 -> 2: `most at once` is 2 after a start alone, against step 10's condition
    (never more than 1); the slots stay at 3.
  - The radio's task stack, async_tcp and the static receive buffers: still wait for step 7.
  - Library entries without their conversion settings, the 32-bit-only IRAM region: they stay
    proposals as 16.8 has them. The owner was not asked about them and no decision is recorded.
- 16.2 (`work_mem_int`) and three rows of 16.8 point to these results.

## Tests

- No test added: a document change. t2 for the request (affected scope: the static and process
  checks) is linked below.

## Regression impact and documentation

- No code, requirement or limit changes. `docs/audits/memory-pipeline-audit.md` only.
- Still open for REQ-CHAT-20261205-018 (the request stays in needs-review): steps 3, 7 (`tasks`
  after an upload and its Lines with a phone joined) and 10b over Wi-Fi, which the coordinator runs
  again when the board is free; step 4 and the gallery copy (operator); step 11's Jobs figure
  after REQ-CRASH-20261206-002's fix, and a screen with a modal open. WORK-000080's waiver (the
  owner's "Waive all three") was not used: it applies only at the request's completion.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-DIAG-001, SOT-PERF-001 -> WORK-000123 -> evidence (pending)

## Transitions

- 2026-12-06T23:58:48.930438+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T00:10:31.573144+00:00 active -> completed by agent-dev-20261206185613-2a7eae
