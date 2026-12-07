# ADR-000228: The web server's listen is verified, cleared and retried; the access point being on is not the page answering

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (network: the web server's start on the device, the link's status)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-NET-006 (new), SOT-UI-011 (the phone screen's address), SOT-STO-003 (unchanged)
**Request:** REQ-CHAT-20261206-011

## Context

On the simple mode's "From phone" screen the access point was on, the board
counted the joined station and showed the address code, and
`GET http://192.168.4.1/` got no answer: three times of three in the
coordinator's full round (`audit167.py`, `audit167w.py`, `qrcheck.py` in one
boot) on three firmware images, never in five shorter sequences.

The firmware listens on port 80 only while the access point is on
(`webServerSetActive`, `firmware/src/web_server.cpp`): `server.begin()` when
it comes on, `socket.closeAll(); server.end()` when it goes off, and a flag
that remembers which of the two was called last.

### What the code says (read, not measured)

* `AsyncServer::begin()` (AsyncTCP 3.4.5, the version linked) returns `void`.
  It makes a connection block, binds it and listens; when the bind fails it
  logs through `log_e` (compiled out in this build) and returns with no
  listening block. Nothing tells the caller.
* lwIP's `tcp_bind()` (`lwip/src/core/tcp.c`) refuses a port with `ERR_USE`
  while **any** connection in any of its four lists (listening, bound,
  active, TIME-WAIT) has that local port, unless the new block has
  `SO_REUSEADDR`, which AsyncTCP does not set (neither does 3.6.1).
* A connection that the server closes first ends in TIME-WAIT and stays
  there for 2 x `TCP_MSL`: 120 s in this build
  (`CONFIG_LWIP_TCP_MSL=60000`).
* Removing the access point's interface (`netif_remove` ->
  `tcp_netif_ip_addr_changed`) aborts the active and the bound connections
  of its address. It does not touch the TIME-WAIT list. `server.end()`
  closes the listener only.
* The status page's WebSocket is closed by the server first:
  `AsyncWebSocketClient` answers a Close frame with its own and calls
  `close(true)` when that is acknowledged. A plain `GET` is closed by the
  client first (`Connection: close`, `curl` reads the body and closes), which
  leaves nothing in TIME-WAIT on the device.

So: a status socket closed, the access point switched off and on again
within two minutes, and `begin()` returns without a listener. The firmware's
flag says "started", nothing is tried again, lwIP answers every SYN on port
80 with a reset until the access point is next started after the two minutes.

### What the logs say

* The failing `qrcheck.py` runs lasted 73 to 75 s, the passing ones 71 to
  72 s; `curl` had a 30 s time-out. The request failed at once: refused, not
  unanswered. A refusal is a missing listener, not a busy task.
* In each failing round the phone screen was opened about 60 s after
  `audit167w.py` closed its status socket, inside the 120 s.
* The five passing sequences had no WebSocket in the preceding access point
  session.

### What is not explained

One round (`qr-b`) passed although a status socket had been closed about
52 s before. With the Python client used there the close is a race: it shuts
its side down as soon as it has read the server's Close frame, and when its
FIN is processed before the server's `close()` the server closes second and
nothing is left in TIME-WAIT. That fits, and it is not shown. A browser waits
for the server to close, so with a real phone the TIME-WAIT connection is
there every time the page is closed or reloaded.

The cause is therefore a **hypothesis that fits every log and has one data
point it explains only by a race**. The firmware now reports it: the first
`web` line of a start that was refused names what held the port
(`time-wait N`), and the console's `web` prints lwIP's lists at any time.
One round on the board confirms or refutes it (`docs/BUILD_AND_TEST.md`).

## Decision

1. **The listen is asked, never remembered.** `ListenKeeper`
   (`core/network/listen_keeper.h`, portable, host-tested) owns the state
   "the page is wanted" and asks the port (`IListenPort::listening()`) after
   every start and on every pass of the main loop. On the device the port's
   answer is `AsyncWebServer::state() == LISTEN`, which is the library's own
   listening block.
2. **A refused start is cleared at once.** When the port is closed after a
   start, the keeper has the port describe what holds it, has the port drop
   what can no longer answer, and starts again in the same call. On the
   device that is `tcp_abort()` under lwIP's lock on the TIME-WAIT
   connections with local port 80 (lwIP removes and frees them: no packet,
   no callback; AsyncTCP no longer refers to a connection it has closed) and
   on a bound, never-listening connection of port 80 (what a failed
   `tcp_listen` leaves behind). Open connections are not touched. This runs
   only while nothing listens on the port, so every connection of it is over
   for this server; their peers were on an access point that has been
   switched off since.
3. **What cannot be cleared is retried.** Every second ten times, then every
   five seconds, for as long as the access point is on. A listener that goes
   away is noticed on the next pass and started again.
4. **Nothing is silent.** Every ordinary start, a refused start with what
   held the port, the first and every tenth failed try with what holds the
   port and the free heap, the recovery and a lost listener are log lines of
   the subsystem `web`. The console has `web`.
5. **The access point being on is not the page answering.**
   `NetworkLinkStatus` has `pageReady`; the device's link asks the web
   server, the simulator's its own server. `GET /status` has `network.page`,
   `GET /diagnostics` `wifi.page`. Every screen that shows the address shows
   it only while the page answers, and is built again when that changes.

## Alternatives

* **Keep the listener for the whole uptime.** No bind after the first, so no
  refusal. It keeps the listening block (about 50 bytes, and where it lies
  depends on when the access point was first switched on) across every
  access point cycle, where the heap's layout after "Wi-Fi off" was measured
  and arranged block by block (REQ-CHAT-20261205-017), and it does not make
  a failed start visible. Not taken.
* **Drop the TIME-WAIT connections when the access point goes off.** The
  bind would then never be refused for this reason, and the board could
  never show whether it had been. It also changes what is freed, and when,
  in the measured switch-off sequence. Not taken; the removal happens only
  when a start was refused.
* **`SO_REUSEADDR` on the listening block, or a newer AsyncTCP.** The
  library creates the block inside `begin()`; setting the option needs a
  patched copy. 3.6.1 has the same `begin()`. Not taken.
* **A shorter `TCP_MSL`.** An sdkconfig change, which this build does not
  have (ADR-000225), and it narrows the window instead of closing it.
* **Only retry.** The retry alone would bring the page back after up to two
  minutes. The phone screen would show "not ready" for that long. Not
  enough.

## Consequences

* The device's adapter reads and clears lwIP's own lists
  (`lwip/priv/tcp_priv.h`), under lwIP's lock, in one place
  (`firmware/src/web_server.cpp`). A change of lwIP's list layout would show
  at compile time.
* Cost: nothing on the heap. The keeper's counters and the port object are
  static memory; a log line is written into the log's ring, which exists
  from the start. Flash and static RAM are in the work record
  (WORK-000131) and the evidence.
* `network.page` and `wifi.page` are new fields of the documented API
  (`docs/API.md`); existing clients ignore them.
* What only the board can show: that lwIP refuses the bind in the failing
  round (the `web` warning with `time-wait N`), that the removal frees the
  port (the same line ends in `listening`, and the page answers), and the
  heap and stack figures of the round. The retry cannot be provoked on the
  board once the removal works; it is shown on the host
  (`tests/unit/test_listen_keeper.cpp`).
