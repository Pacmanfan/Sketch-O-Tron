# Request: The board restarted with a fatal error when the full mode's Jobs screen was show

**Request ID:** REQ-CRASH-20261206-002
**Source:** crash
**Type:** CRASH
**Priority:** HIGH
**Created:** 2026-12-06T18:54:18-05:00
**Status:** completed
**Attachments:** - `tmp/crash-jobs/audit167-b8bb25d.log`
- `tmp/crash-jobs/backtrace-decoded.txt`

## Original User Statement

> The board restarted with a fatal error when the full mode's Jobs screen was shown. Firmware b8bb25d on the real ESP32-2432S028R, 2026-12-06, during the coordinator's run of tmp/memtest/audit167.py (step 11: console command 'screen N' for every screen, then 'lvmem'). After 'screen 8' (reply 'screen jobs') the board printed 'Guru Meditation Error: Core 1 panic'ed (StoreProhibited). Exception was unhandled.' and restarted (rst:0xc SW_CPU_RESET). 19 jobs and 31 pictures were stored on the card. Backtrace (first 9 frames, the log cut the rest): 0x40244e22 0x400dcfab 0x400f9373 0x40243395 0x400d5ab2 0x400d5b4a 0x400d9eba 0x400da1e7 0x400d9f85, decoded against the b8bb25d build: lv_memcpy (lv_string_builtin.c:105) <- lv_draw_label (lv_draw_label.c:96) <- lv_label_event draw_main (lv_label.c:835) <- lv_obj_event_base <- event_send_core <- lv_obj_send_event <- lv_obj_redraw (lv_refr.c:116) <- refr_obj <- lv_obj_redraw. lv_draw_label.c:96 copies the label's draw descriptor into memory from lv_malloc without checking it, so this is LVGL's 28 KB pool running out while the Jobs screen is drawn. Before it, lvmem showed max_used 15,552 of about 26,600 (free 11,272 at the lowest, on the Params screen); the screens before and after it (browser, detail, convert, params, prepare, manual, drawing, import, settings and all simple-mode screens) did not crash. The system heap was fine: free 87,332, largest 57,332, failed allocations 0. Expected: the Jobs screen opens with any number of stored jobs (up to the limit) without exhausting the LVGL pool, and no screen can crash the device when the pool is short. Not yet reproduced a second time: the owner was using the board afterwards.

## Classification

- Type: CRASH (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: crash
- classification:
  - proposed_type: CRASH (override)
  - final_type: CRASH
  - heuristic_type: CRASH (confidence high)
  - validation: PASS
  - classifier_reason: reported fatal runtime failure: Backtrace, fatal error
  - evidence: 'fatal error' [head]; 'Backtrace' [head]

## Inferred Intent (agent interpretation — not user statement)

Recorded by agent-dev-20261206185616-dcb10d after the investigation (WORK record: see Traceability).

- OBSERVED FACT: the board (b8bb25d) restarted with `StoreProhibited` in `lv_memcpy` <- `lv_draw_label` (lv_draw_label.c:96) right after the console's `screen 8` (Jobs) with 19 jobs and 31 pictures stored; no `lvmem` reply followed; the system heap was not short.
- Intent: find why the Jobs screen takes LVGL's whole pool and fix that cause, not the symptom: the list must not grow with the number of jobs (AGENTS.md: long touchscreen lists are paged). Check every other list, menu and dialog of the touchscreen for the same pattern and state each one's worst case. Add a guard so that a short pool gives a reduced screen instead of a restart. `LV_MEM_SIZE` is not made smaller, and not larger unless measured as necessary. A host test reproduces the exhaustion with the pool as on the device.
- Not in scope: LVGL itself (in the PlatformIO library cache, not patched), the system heap, the browser interface, the memory audit document (another request's).
- The board is not touched by this request (the owner is using it): the board check is the coordinator's.

## Observed / Unknown

- Observed: see the original statement above; the attachments `tmp/crash-jobs/audit167-b8bb25d.log` and `tmp/crash-jobs/backtrace-decoded.txt`.
- Unknown at intake: whether the pool was really exhausted (the report's reading), and by what.
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

## Follow-up Context

_No follow-up yet._



## Crash Evidence Discovery 2026-12-06T23:56:30.064398+00:00

- Crash dump: _none found in log/dump/ (or fallback none configured). Record unavailable._
- Logs: _none found_
- Recent commits:
```
097e104 Phone screen of the simple mode: Wi-Fi join code until a phone has joined, then the address code (REQ-CHAT-20261206-005, WORK-000122, SOT-UI-011)
3abb61e The motor-hardware rule in AGENTS.md and the no-motor-gpio message follow V3, as the owner approved (REQ-AUTO-20261128-002, WORK-000117, ADR-000222)
d2f4aed Board verification of the devtool fix recorded (REQ-CHAT-20261206-004, WORK-000121, VER-000127)
b626539 REQ-CHAT-20261128-004 (kiosk mode at power-on) completed with the owner's gate waiver for the cancelled WORK-000037
b8bb25d devtool.py connects to the board without restarting it; busy check before a flash (REQ-CHAT-20261206-003, WORK-000120, SOT-DIAG-002)
ccff5aa Pattern and Crosshatch at values measured over rounds of simulated drawings; default picture ideas (REQ-CHAT-20261205-003, WORK-000118)
ad3e101 Shapes drawn around the stylus from the Manual screen: circle, square, triangle, star, heart (REQ-CHAT-20261203-002, WORK-000119, ADR-000223)
fce036d QR code of the bro
```
- Changed files (git status):
```
M requests/needs-review/2026-11-24-process-change-configure-the-d-req-chat-20261124-001.json
 M requests/needs-review/2026-11-24-process-change-configure-the-d-req-chat-20261124-001.md
?? requests/inbox/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-006.json
?? requests/inbox/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-006.md
?? requests/inbox/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-007.json
?? requests/inbox/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-007.md
?? requests/processing/2026-12-05-the-device-is-plugged-in-and-r-req-chat-20261205-012.json
?? requests/processing/2026-12-05-the-device-is-plugged-in-and-r-req-chat-20261205-012.md
?? requests/processing/2026-12-06-the-board-restarted-with-a-fat-req-crash-20261206-002.json
?? requests/processing/2026-12-06-the-board-restarted-with-a-fat-req-crash-20261206-002.md
```
- If reproduction attempted, record result under ## Reproduction Attempt

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000125
- Evidence: pending
