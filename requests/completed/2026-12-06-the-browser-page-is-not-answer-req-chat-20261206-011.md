# Request: The browser page is not answered on the simple mode's From phone screen after a 

**Request ID:** REQ-CHAT-20261206-011
**Source:** chat
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T22:13:06-05:00
**Status:** completed
**Attachments:** - `tmp/pagebug/audit167-qr-f39efa7-round.log`
- `tmp/pagebug/audit167-f39efa7-round.log`
- `tmp/pagebug/audit167-w-f39efa7-round.log`

## Original User Statement

> The browser page is not answered on the simple mode's From phone screen after a certain sequence of access-point sessions, although the access point is on and the board sees the phone. Measured by the coordinator on the real ESP32-2432S028R, 2026-12-06, with this PC's Wi-Fi as the phone (curl --interface wlo1 to http://192.168.4.1/). Fails 3 of 3 times in this sequence in one boot (tmp/memtest/sdkround.sh): audit167.py (reset; console wifi on, this PC joins, GET / 200, status page held 60 s, phone upload and Lines, a job download, wifi off; three more wifi on/off cycles; screen N for all 22 screens, which shows the phone screen, screen 15, for about 2.5 s), then audit167w.py (console wifi on, GET / 200 with 1,936 bytes, status page 60 s, upload, Lines, download 200, wifi off, 6 s, the upload deleted), then 2 s later qrcheck.py (screen 15 = the phone screen switches the access point on; 4 s; the PC joins; /status says active true, clients 1, address 192.168.4.1; GET / returns '000 0', no answer). Firmware 1f7d8ff with the stock libraries, 1f7d8ff with the rebuilt libraries (the sdkconfig candidate) and f39efa7: the same result each time (tmp/pagebug/audit167-qr-1f7d8ff-stock.log, audit167-qr-1f7d8ff-sdkall.log, audit167-qr-f39efa7-round.log). The join code / address code switching still worked in those runs (lvmem 17,292 / 17,488, station seen after 0.3 s). Not failing, all on f39efa7 in one boot: three console sessions 3 s and 150 s apart (audit167-bind-f39efa7.log), the same with a job download before the quick restart (audit167-bind-f39efa7-dl.log), the phone screen right after those (audit167-qr-f39efa7-a.log), audit167w.py followed 2 s later by qrcheck.py without audit167.py before them (audit167-qr-f39efa7-b.log), and a 2.5 s visit to the phone screen followed by console and phone-screen sessions in turn (audit167-glitch-f39efa7.log). On 097e104 the phone screen's GET / answered 200 in a run that followed a restart. One difference seen between failing and passing runs: before the failing phone-screen visit the idle heap was free 83,180-83,196 where passing runs had 86,956-87,172, and that 3.6 KB less first appears in audit167's log after its pass over all screens (free 87,096 before the pass, 83,476 after it; largest block 49,140 before, 29,684 after). Not known: whether curl was refused or timed out, whether the page comes back later in the same access-point session or after a new one (the next script restarts the board), and whether a phone's browser behaves as curl does. Expected: whenever the phone screen shows the address code, http://192.168.4.1 answers; if the web server cannot start, the firmware retries or says so on the screen and in the log, and never stays silent.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: Fails, failing, glitch, is not
  - evidence: 'is not' [head]; 'Fails' [head]; 'failing' [head]; 'glitch' [head]; 'failing' [body]

## Inferred Intent (agent interpretation — not user statement)

- Observed (the coordinator's board rounds): on the phone screen the access point is on, the board counts the joined station and shows the address code, and `GET http://192.168.4.1/` is refused; 3 of 3 in the full round on three firmware images, 0 of 5 in shorter sequences.
- Intent: find the cause by reading the code (ours, AsyncTCP, ESPAsyncWebServer, lwIP as installed) and say which board run confirms or refutes it; make the page answer whenever the access point is on; a web server that cannot start retries and says so in the log, and no screen shows an address that does not answer; a host test of the logic above the sockets and a plain statement of what only the board can show; no standing allocation, the cost stated. The board is the coordinator's: nothing of this request runs on it.
- Result: the cause is a hypothesis that fits every log and has not been seen on the board (lwIP refuses to bind port 80 while a connection the server closed first is in TIME-WAIT, two minutes, across the access point's off and on; the web server library returns from its start without a listener and without an error). The firmware now verifies, clears, retries and logs the listen, and reports whether the page answers (SOT-NET-006, ADR-000228). The board check is described in `evidence/VER-000138/board-sequence.txt`.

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

- Intent: recorded above (Inferred Intent)
- Requirement: SOT-NET-006 (new), SOT-UI-011 (the phone screen's address) in `docs/requirements/sketch_o_tron.md`
- Decision: ADR-000228
- Work: WORK-000131
- Evidence: VER-000138 (test run 20261206T225752-246430)
- Open: the round on the board with this firmware (the coordinator's check); until then the cause is a hypothesis
