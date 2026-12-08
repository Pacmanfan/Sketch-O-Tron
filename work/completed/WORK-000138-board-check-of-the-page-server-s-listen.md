# WORK-000138: Board check of the page server's listen recorded: the bind refused and the page lost without the change, the start cleared and the page answering with it, from the coordinator's two logs

**Test-Run:** 20261207T232842-729576
**Test-Run:** 20261207T233011-737950
**Status:** completed
**Type:** DOCUMENTATION
**Request:** requests/processing/2026-12-06-record-the-coordinator-s-board-req-chat-20261206-016.md
**Requirements:** SOT-NET-006
**Decision:** ADR-000228
**Evidence:** VER-000150

## Scope

REQ-CHAT-20261206-016. The change of REQ-CHAT-20261206-011 (the web server's
listen verified, cleared, retried and logged; SOT-NET-006, ADR-000228,
WORK-000131, VER-000138) was completed without a board run, and its records
and `docs/KNOWN_LIMITATIONS.md` say that the cause of the board's failure is
a hypothesis. The coordinating session has since run the short board
sequence of `evidence/VER-000138/board-sequence.txt` on the real
ESP32-2432S028R, once on a firmware without the change and once on feb4f0f
with it, and gives its reading of the two logs in this request.

In scope: both logs read and every figure and quoted line of the request
checked against them; the logs and the script kept in an evidence record;
the board's result, and what the board did not show, written into the
current documents that said "not seen on the board" for this change. No
code, no test and no requirement text changes. This session did not open
the serial port, ran nothing against the board and repeated no measurement.

## Implementation

**The logs.** `tmp/pagebug/audit167-page-sdkall-f39efa7-old.log` (run 1,
23:20:26) and `tmp/pagebug/audit167-page-feb4f0f.log` (run 2, 23:31:49),
byte for byte the script's own output in `tmp/memtest/`, copied to
`evidence/VER-000150/` with the script (`tmp/pagefix/pagecheck.py`) and the
boot log of feb4f0f.

**What they show.** The script does a `GET /`, then a `GET /` whose socket
the PC holds open so that the board closes its side first, then switches
the access point off and, five seconds later, on again and asks for the
page.

1. Run 1, a firmware without the change (by its label f39efa7 built with
   the rebuilt libraries; the log shows a firmware that has no `web`
   command): first page 200 with 1,936 bytes in 0.023 s; the held request
   2,106 bytes, closed by the board first after 0.2 s; at the second start
   `[727211][E][AsyncTCP.cpp:1499] begin(): bind error: -8`; the page then
   `000 0 in 0.007592 s`.
2. Run 2, feb4f0f: `page server listening` at 9.909 s, first page 200 with
   1,936 bytes in 0.040 s; the held request as before, after which `web`
   has `time-wait 1 (oldest 2 s)` on port 80; `page server closed (port 80:
   listen 0, open 0, time-wait 1 (4 s), bound 0; heap 83988/47092)`; at the
   second start the same `bind error: -8` and, 11 ms later, `page server:
   start refused (port 80: listen 0, open 0, time-wait 1 (12 s), bound 0;
   heap 81136/49140); 1 closed connection(s) dropped, listening`; `web`
   then `starts 2, tries 2, failed 0, starts after dropping closed
   connections 1 (dropped 1), listener lost 0` and `listen 1, open 0,
   time-wait 0`; the page 200 with 1,936 bytes in 0.051 s.

-8 is lwIP's `ERR_USE` and line 1499 of AsyncTCP 3.4.5 is the error line of
`AsyncServer::begin()` after its bind (read in the installed sources).

**The request's text against the logs.** Every figure and quoted line that
the request gives for the two runs is in the logs as quoted. What needs
saying beside it:

- The flash, the boot check and "ready: free heap 139,416 largest 57,332"
  are not in the two logs. The `ready:` line is in the boot log, now kept;
  that log also has two core-dump and two I2C error lines before the
  banner, as the boot log of f39efa7 in `evidence/VER-000137/` has, so
  "clean" means no backtrace. The
  backup before the flash is the coordinator's statement: the 4 MB file is
  in `hardware/backup/`, no log of its reading was seen.
- "The cause is confirmed" holds for the mechanism: a connection that the
  board closed first, the bind refused, no answer without the change. The
  first log cannot show what held the port (that firmware has no `web`);
  the second, doing the same steps, shows it. Which connection it was in
  the full round is not settled by either (below).
- The browser session on feb4f0f: the page was live 1.0 s into the
  browser's log, with the phone screen shown, as the request says. The same
  session then ended with ten requests refused for want of memory, one
  failed load and `browser exit 1`, which is REQ-CHAT-20261206-014's
  subject and not this change's. Its log and the one with the `tasks`
  reading of 10,472 are kept by that request in `evidence/VER-000143/`
  (the same bytes as the files the request names).

**A statement of the earlier records corrected by the logs.** ADR-000228
and WORK-000131 say that the library's `log_e` is compiled out in this
build. Both firmwares printed it. The conflict is recorded and resolved in
the ADR, which is the current document: an addendum, with a pointer at the
sentence. The decision does not depend on it (`begin()` still tells its
caller nothing). WORK-000131 is completed and stays as written.

**Not verified on the board** (none of it was asked of this request, which
runs nothing on the board; each is said in the documents below):

- the full round of about twelve minutes in which the fault was first seen,
  on either firmware; with it, that the connection left behind there was a
  status socket's. The check made its connection with a held `GET /`, and
  the browser session on feb4f0f ended with `time-wait 0`;
- the retry of a start that cannot be cleared: it cannot be provoked once
  the removal works; host only;
- a screen without the address: the page listened again at once; host only;
- a real phone;
- the main loop's stack while a refused start is logged: `tasks` was read
  in two other sessions on feb4f0f, neither with a refused start (10,472
  and 10,664 bytes of 16,384 never used);
- what the change costs in heap over a round: the two runs differ in their
  libraries and in the board's uptime;
- more than one run on each of the two firmwares.

Documents:

- `docs/KNOWN_LIMITATIONS.md`: the entry "The page answering after the
  access point was switched off and on, on the board" now gives what ran
  on the board, with the lines, and the list above in place of "Not yet
  done: the round on the board with this firmware".
- `docs/decisions/ADR-000228-…`: an addendum with the board's check, the
  correction and what is still open; two pointers to it in the context.
  `docs/decisions/decisions.txt`: the row's "to be confirmed on the board"
  replaced by what was seen and what was not.
- `docs/BUILD_AND_TEST.md`: the board check's description names the
  library's line and says that the check was run with a held `GET /`.
- `docs/audits/memory-pipeline-audit.md` 16.10: the estimate's "to be
  checked on the board and handled as a request of its own" has a note
  with where both were done.
- `evidence/VER-000150-work-000138-pass.md` and `evidence/VER-000150/`
  (`README.md`, the two logs, `pagecheck.py`, `boot-feb4f0f.log`).

Left as they are: `docs/PERFORMANCE.md` (it has no row for this change; the
logs' heap lines are not a before and after), the requirement SOT-NET-006
(the behaviour is unchanged), and the completed records of
REQ-CHAT-20261206-011 (WORK-000131, VER-000138, the request): what was
known then.

## Tests

- No test added: documents and evidence only.
- t2 for this request in the private tree `build/req016-debug` (built
  first), runs 20261207T232842-729576 and, after the last wording of
  the documents, 20261207T233011-737950: the four process and
  documentation audits were selected, ran and passed both times;
  classification PASS. No product test was selected. Both runs are linked
  as **Test-Run:**.
- The board's measurements are the coordinating session's.

## Regression impact and documentation

- None on behaviour: no code, test or requirement text changed. Four
  documents and the decision manifest changed, listed above.

## Traceability

REQ-CHAT-20261206-016 -> SOT-NET-006 -> ADR-000228 (addendum) -> WORK-000138 -> VER-000150
(adds the board's result to REQ-CHAT-20261206-011 -> WORK-000131 -> VER-000138)

## Transitions

- 2026-12-08T04:21:56.525119+00:00 created in active by agent-dev-20261207231550-1f942e
- 2026-12-08T04:30:43.470790+00:00 active -> completed by agent-dev-20261207231550-1f942e
