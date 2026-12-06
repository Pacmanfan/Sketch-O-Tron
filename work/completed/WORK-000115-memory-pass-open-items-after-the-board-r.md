# WORK-000115: Memory pass, open items after the board runs of 2026-12-06: audit 16.6-16.8 brought up to date, the access point's stop before the settings save tested

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-NET-001, SOT-DIAG-001
**Evidence:** VER-000121

## Scope

Memory pass, open items after the board runs of 2026-12-06: audit 16.6-16.8 brought up to date, the access point's stop before the settings save tested

## Implementation

The needs-review reason of REQ-CHAT-20261205-018 (2026-12-06T03:27) left four items. This record
settles what can be settled without the board and the owner.

- Item 2 (B9, "updateSettings stops the access point before it writes the settings file"): done
  in ecdab20 (REQ-CHAT-20261205-017, `Application::updateSettings`, `apStopsFirst`), untested
  until now. `tests/integration/test_app.cpp`: `app_access_point_stops_before_the_settings_are_saved`.
- Item 1 (audit 16.7 steps 1-11): `docs/audits/memory-pipeline-audit.md` 16.9 maps each step to
  the coordinator's board runs of 2026-12-06 (`tmp/memtest/*-88cbcf7.log`, `boot-44e3399.log`,
  `boot-5f30ed6.log`) with their figures, and names the steps not covered: `tasks` (2/5, 6, 7),
  3 (status page held open), 6's `wifi heap:` lines, 9 (three more access point cycles), 10's
  `most at once`, 11 (`lvmem` per screen), step 1's lines on the current build; 4 (a drawing) and
  10's gallery copy stay manual. `tmp/memtest/audit167.py` (not committed; the coordinator's
  board scripts live there) runs every one of them except 4 and the gallery copy, never moving
  the machine. Not run here (the board is the coordinator's).
- Item 3 (audit 16.8): 16.9 marks streaming JPEG decode and the browser's re-encode done by
  REQ-CHAT-20261205-017, the preview strips moot (the 168 x 120 buffer is the Picture screen's
  too since 44e3399, its place kept free beside conversions, 88cbcf7), and lists what still needs
  a board figure or the owner.
- 16.6 B9's status updated.

## Tests

- `app_access_point_stops_before_the_settings_are_saved` (integration): with the access point on
  and the next settings write failing, switching it off returns the error, the access point is
  off and the stored setting unchanged; the next save stores it; switched on with a failing save
  it does not start; a restart on the same storage starts with it off.
- t2 in a private tree (`build/req018-debug`, `--build`): devsys/structure, the audits,
  sot_unit 246, sot_integration 90 (the new case included), sot_firmware/build; PASS. Built
  before another agent's uncommitted edits of 12:06-12:08 (pipeline.*, lv_conf.h, ui_kiosk.cpp).

**Test-Run:** 20261206T120547-1646284 (t2, affected scope, PASS)

## Regression impact and documentation

- Test and audit text only; no product code changes. `docs/audits/memory-pipeline-audit.md`
  (16.6 B9, new 16.9).
- Open, for the coordinator and the owner: the board steps of 16.9 (`audit167.py`), then the
  proposals that wait for their figures (LVGL pool, the radio's task stack, async_tcp 6 KB and
  static receive buffers, card slots 3 -> 2) and the owner's decisions (project sdkconfig
  rebuild with an ADR, library entries without their conversion settings). WORK-000080's waiver
  only at the request's completion, after these.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-NET-001, SOT-DIAG-001 -> WORK-000115 -> VER-000121

## Transitions

- 2026-12-06T17:03:59.225294+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T17:09:09.890268+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
