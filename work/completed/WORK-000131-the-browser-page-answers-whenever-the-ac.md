# WORK-000131: The browser page answers whenever the access point is on: the web server's listen verified, cleared, retried and logged

**Test-Run:** 20261206T225752-246430
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-the-browser-page-is-not-answer-req-chat-20261206-011.md
**Requirements:** SOT-NET-006, SOT-UI-011
**Decision:** ADR-000228
**Evidence:** VER-000138
**Test-Suites:** sot_unit, sot_integration, sot_simulator, sot_firmware
**Investigation-Outcome:** FIX_IMPLEMENTED

## Scope

REQ-CHAT-20261206-011. On the simple mode's "From phone" screen the access
point is on, the board counts the joined station and shows the address code,
and `GET http://192.168.4.1/` gets no answer: 3 of 3 in the coordinator's
full round (`audit167.py`, `audit167w.py`, `qrcheck.py`, one boot) on three
firmware images, 0 of 5 in shorter sequences.

1. Find the cause by reading the code (ours, AsyncTCP, ESPAsyncWebServer,
   lwIP as installed) and say which board run confirms or refutes it.
2. Whenever the access point is on, the page answers; a server that cannot
   start retries and says so in the log; the phone screen shows no address
   that does not answer.
3. A host test of the logic above the sockets, and a plain statement of
   what only the board can show.
4. No standing allocation; the cost stated.

The board was not touched: nothing here ran on it. The board check is the
coordinator's.

## Investigation

OBSERVED FACT (the coordinator's logs, `tmp/pagebug/`, `tmp/memtest/`):

- Failing rounds: `clients 1`, address 192.168.4.1, `curl` prints `000 0`.
- The failing `qrcheck.py` runs lasted 73 to 75 s from their first log line
  to the log file's last write, the passing ones 71 to 72 s; `curl` had a
  30 s time-out. The request therefore failed at once: it was refused, it
  did not time out.
- In each failing round the phone screen was opened about 60 s after
  `audit167w.py` closed its status socket (WebSocket).
- The five passing sequences had no WebSocket in the access point session
  before the one that was tested.

OBSERVED FACT (code, read in the installed versions):

- The firmware starts the web server with every access point
  (`server.begin()`) and remembered the call in a flag (`g_started`).
- `AsyncServer::begin()` (AsyncTCP 3.4.5) is `void`; when `tcp_bind` fails
  it logs with `log_e` (compiled out) and returns without a listening block.
- lwIP's `tcp_bind()` returns `ERR_USE` while any connection in its
  listening, bound, active or TIME-WAIT list has the local port, unless the
  new block has `SO_REUSEADDR` (AsyncTCP does not set it).
- TIME-WAIT lasts 2 x `TCP_MSL` = 120 s in this build. Removing the access
  point's interface aborts the active and bound connections only.
- `AsyncWebSocketClient` closes its connection itself once its Close frame
  is acknowledged: the server is the first to close, which ends in
  TIME-WAIT when the peer's FIN comes after it. A plain `GET` that `curl`
  makes is closed by `curl` first and leaves nothing in TIME-WAIT.

HYPOTHESIS (fits every log; not seen on the board): the status socket that
`audit167w.py` closed was still in TIME-WAIT when the phone screen started
the access point again; `tcp_bind` refused port 80; `begin()` returned
without a listener; the flag said "started"; nothing tried again; lwIP
answered the SYN with a reset.

NOT EXPLAINED by it without a further assumption: round `qr-b` passed
although a status socket had been closed about 52 s before. The Python
client shuts its side down as soon as it has read the server's Close frame;
when its FIN is processed before the server's own `close()`, the server
closes second and nothing is left in TIME-WAIT. Plausible, not shown.

NOT FOUND: the 3.6 KB by which the heap was lower in the failing rounds.
Under the hypothesis it is not a cause (the bind is refused for the port,
not for memory; 47 KB and more were free). What holds it was not
identified here; `heapmap` after `audit167.py` would show it.

Ruled out by reading: a different path for the phone screen than for the
console's `wifi on` (both go through `Application::updateSettings` to
`WifiApLink::start`); `begin()` called twice or `end()` missed (guarded); a
request stuck on the main loop (the symptom is a refusal, and the
semaphore is balanced); memory at `begin()`.

WHAT DECIDES IT: the firmware now writes, for a start that lwIP refused,
`page server: start refused (port 80: ... time-wait N ...); N closed
connection(s) dropped, listening`, and for every end of an access point
session `page server closed (port 80: ... time-wait N ...)`. In the failing
round the hypothesis is confirmed by the first line followed by an
answering page, and refuted if the page fails without it; the console's
`web` then prints lwIP's lists for the port. A one-minute sequence that
does not depend on the round is in `docs/BUILD_AND_TEST.md` and in the
evidence.

## Implementation

- `core/network/listen_keeper.h/.cpp` (new, portable): `ListenKeeper` over
  `IListenPort` (`open`, `close`, `listening`, `dropStale`, `describe`).
  `want(on, now)` starts or closes; `poll(now)` on every pass of the main
  loop. A start asks the port; closed: describe, drop what is stale, start
  again; still closed: next try in 1 s (ten times), then every 5 s. A
  listener that went away is started again. `ready()` is atomic. Every step
  is a log line (tag `web`); nothing is allocated.
- `firmware/src/web_server.cpp/.h`: the port is `server.begin()`,
  `server.state() == LISTEN`, `socket.closeAll(); server.end()`; `describe`
  counts lwIP's connections of port 80 per list under lwIP's lock
  (`lwip/priv/tcp_priv.h`) with the free heap; `dropStale` is `tcp_abort()`
  on the TIME-WAIT connections of port 80 and on a bound, never-listening
  one. `webServerSetActive` is `want` + `poll`; `g_started` is gone.
  New: `webServerListening()`, `webServerReport()` (console `web`),
  `webServerBegin(api, log)`.
- `core/hal/hal.h`: `NetworkLinkStatus::pageReady` (default true).
- `firmware/src/esp_platform.h/.cpp`: `WifiApLink::setPageReady(fn)`;
  `status()` asks it while the access point is on.
- `firmware/src/main.cpp`: the hook, the console's `web`, the help line,
  `wifi on` says when the page is not answering.
- `core/network/api.cpp`: `network.page` (status), `wifi.page`
  (diagnostics).
- `ui/cyd/ui.h`, `ui.cpp`, `ui_kiosk.cpp`, `ui_settings.cpp`:
  `Ui::pageAnswers()`; the phone screen, Import, the Wi-Fi settings and the
  wizard's Wi-Fi step show the address only while the page answers; `tick()`
  builds them again when that changes, not under a finger.
- Simulator: `LoopbackNetworkLink::setPageReady`, fed from
  `HttpServer::listening()`; `HttpServer::stopListening()` (the open
  connections stay), which `listen()` now uses instead of `close()`.
- Tests' fixture: `TestNetwork::pageReady`.

## Tests

- New, `tests/unit/test_listen_keeper.cpp` (8 cases, in `sot_unit_tests`):
  the ordinary start and close; the board's failure (a port held by closed
  connections: refused, cleared and listening in the same call, with the
  log line); a control that a port which is not asked stays closed; tries
  until the port opens (1 s ten times, then 5 s; the first and every tenth
  logged; the recovery logged); a removal that does not help; no tries once
  the link is off; a listener that went away; nothing allocated.
- New, `tests/simulator/test_simulator.cpp`:
  `sim_kiosk_phone_shows_no_address_while_the_page_does_not_answer` and
  `sim_full_mode_shows_no_address_while_the_page_does_not_answer`.
- Extended, `tests/integration/test_status_text.cpp`: `network.page` and
  `wifi.page` with the page answering, not answering and the access point
  off; the text and the tree stay byte for byte the same.
- They fail without the change: with `pageAnswers()` ignoring `pageReady`
  both simulator cases fail; with `dropStale()` not called three keeper
  cases fail (run on the host, then restored).
- t2: run 20261206T225752-246430, PASS (linked above): the audits, the
  browser group (28) and the firmware build ran; `sot_unit` (267),
  `sot_integration` (96), `sot_simulator` (45) and `sot_image_regression`
  (4) were the unchanged binaries that had passed in the run before it.
  That run, 20261206T225248-218752, ran every group and was FAIL on one
  browser check, "the connected path is rendered in the browser (0 dark
  pixels)", against the shared `build/debug` simulator (built before this
  change, so it does not contain it) on a loaded machine (load average
  about 30); the same binary passed it in the linked run. FLAKY, as recorded before
  (VER-000104); cited, not linked.
- The browser test by hand against this change's simulator
  (`node tests/web/e2e.mjs build/req011-debug/sketch-o-tron-sim`): 28 of 28.
- `pio run -e cyd-i2c100` and `-e cyd` succeed in the private build
  directory `build/req011-pio`.

## Cost (firmware, env `cyd-i2c100`, e4a0d47 against this change, same toolchain)

- Flash: 2,121,946 -> 2,125,826 bytes used (+3,880); `firmware.bin`
  2,196,448 -> 2,200,736 (+4,288), 420,704 bytes of the partition left.
- Static RAM (data + bss): 81,884 -> 81,972 bytes (+88): the keeper 72,
  the port object 4, two flags and a function pointer.
- Heap: no standing allocation. A `web` log line goes into the log's ring
  (made at the start); the serial mirror copies it into a string of up to
  160 bytes for the time of the print, as for every log line. One line per
  access point start and one per end.
- Stack: while such a line is written, 832 bytes of frames on the main
  loop's task below `webServerSetActive` (32 + 128 + 144 + 256 + 272, from
  the image's `entry` instructions), above the log's own append and print.
  That task has 16 KB; the board's earlier rounds left 10.2 KB never used.
- Every pass of the main loop: one read of the library's listening block.
  lwIP's lock is taken only when a start was refused, at the end of an
  access point session, and by the console's `web`.

## Regression impact and documentation

- `GET /status`, the status socket and `GET /diagnostics` have one more
  field each; existing clients ignore it (the browser interface does).
- `HttpServer::listen()` keeps open connections; it was called once, at
  start, with none.
- The simulator's screens show "(starting...)" instead of an address when
  its local server could not listen (before: an address with port 0).
- The console's `wifi on` reply keeps its first words (`wifi: access point
  on`), which the coordinator's scripts wait for.
- Documentation: `docs/requirements/sketch_o_tron.md` (SOT-NET-006),
  `docs/requirements/requirements.txt`, `docs/decisions/ADR-000228-…`,
  `docs/decisions/decisions.txt`, `docs/API.md` (6.1, 6.2),
  `docs/BUILD_AND_TEST.md` (console `web`, the board sequence),
  `docs/ARCHITECTURE.md`, `docs/KNOWN_LIMITATIONS.md`.

## Open

- **The board has not run this firmware.** The cause is a hypothesis until
  the log shows the refused start; the fix is verified on the host only for
  the logic above the sockets. Only the board can show that lwIP refuses
  the bind, that removing the TIME-WAIT connections frees the port, that
  the page then answers, and what the round costs in heap and stack.
- The retry path cannot be provoked on the board once the removal works;
  it is shown on the host only.
- The 3.6 KB of heap that the failing rounds were lower by is unidentified.
- Seen while reading, not changed: AsyncTCP 3.4.5's `tcp_error` resets the
  callbacks of a connection lwIP has already freed; `_tcp_listen_api` leaves
  the bound block behind when `tcp_listen` fails (the removal here covers
  that one); `AsyncWebSocket`'s client list is read by the main loop
  without the library's lock (as before this change).

## Traceability

REQ-CHAT-20261206-011 -> SOT-NET-006, SOT-UI-011 -> ADR-000228 -> WORK-000131 -> VER-000138

## Transitions

- 2026-12-07T03:46:53.309508+00:00 created in active by agent-dev-20261206221338-837ed6
- 2026-12-07T04:05:02.841634+00:00 active -> completed by agent-dev-20261206221338-837ed6
