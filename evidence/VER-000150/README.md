# VER-000150: the board's check of the page server's listen (REQ-CHAT-20261206-016, WORK-000138)

The change of REQ-CHAT-20261206-011 (SOT-NET-006, ADR-000228, WORK-000131)
was completed with `evidence/VER-000138-work-000131-pass.md`, which says
that nothing had run on the board and that the cause of the board's failure
was a hypothesis. The coordinating session then ran the check that
`evidence/VER-000138/board-sequence.txt` (sequence A) describes, on the real
ESP32-2432S028R, on 2026-12-06, once on a firmware without the change and
once on feb4f0f with it. This record keeps the two logs and says what they
show. VER-000138 and WORK-000131 are left as they were written.

**Who measured.** The coordinating session, with `pagecheck.py` through the
serial console and this PC's Wi-Fi (`wlo1`) as the phone. The session that
wrote this record did not open the serial port, ran no script against the
board and repeated nothing: it read the logs.

## Files

| File | What it is | sha256 |
| --- | --- | --- |
| `audit167-page-sdkall-f39efa7-old.log` | run 1, 2026-12-06 23:20:26 EST: a firmware without the change (by its label f39efa7 built with the rebuilt libraries) | `b6eb6d9daa2d064de47d42c9bf46ad954dbb7e0cc4c83ca1edec6a78f989b9a5` |
| `audit167-page-feb4f0f.log` | run 2, 2026-12-06 23:31:49 EST: firmware feb4f0f (the shipped libraries), with the change | `9531ea1325b5851a6c77106ce7a1692584f4f264debe7c7821b8f7ee77167fb3` |
| `pagecheck.py` | the script that wrote both (`tmp/pagefix/pagecheck.py`, last changed 23:01, before both runs). It imports the coordinator's `tmp/memtest/audit167.py`, which is not kept here | `501464b26bd6a3701032eb587426ab027fbeddc345bdee6f74098bd36748e2f0` |
| `boot-feb4f0f.log` | `devtool.py boot` after feb4f0f was flashed, 23:31:48 EST, one second before run 2 began (`tmp/memtest/boot-feb4f0f.log`) | `1ca66b129c651511807e07228ebe9e27691641e121e210d01427e19d118d77c8` |
| `run-<run id>.json` (two) | this request's t2 runs (the process and documentation audits; no product code changed) | |

The two logs are byte for byte the files the request attaches
(`tmp/pagebug/`) and the script's own output (`tmp/memtest/`, written at
23:21:07 and 23:32:28).

## What the script does

1. `wifi on`, the PC joins the access point, `GET /` with `curl`.
2. A `GET /` over a socket that the PC keeps open: the board answers and
   closes its side first, the PC closes half a second later. That leaves
   the board's connection in TIME-WAIT (120 s in this build, by
   ADR-000228's reading of its configuration).
3. The PC leaves, `wifi off`, five seconds, `wifi on`, the PC joins,
   `GET /` again.

The console's `web` is asked at each step, and at the end the entries of
the device's log with the tag `web` (`GET /diagnostics`).

## Run 1: without the change

The log does not name its firmware; the label and the request do. What the
log itself shows is a firmware from before the change: it answers `web`
with its list of commands, and none of the 26 entries of its log has the
tag `web`.

| Step | Log |
| --- | --- |
| first access point | `GET http://192.168.4.1/ (first access point): 200 1936 in 0.023302 s` |
| the held request | `held GET: 2106 bytes read, the board closed its side first: yes (after 0.2 s)` |
| access point on again | `[727211][E][AsyncTCP.cpp:1499] begin(): bind error: -8` |
| the page | `GET http://192.168.4.1/ (second access point): 000 0 in 0.007592 s` |
| the script's verdict | `first page 200 \| board closed the held GET first yes \| page after off/on FAILED` |

`-8` is lwIP's `ERR_USE`, "address in use" (`lwip/err.h` of the installed
libraries); line 1499 of AsyncTCP 3.4.5 is the `log_e("bind error: %d", err)`
of `AsyncServer::begin()` after `tcp_bind`. `000 0` after 7.6 ms is `curl`
getting no HTTP answer at once.

Not in this log: what the port held. This firmware has no `web` command, so
the connection in TIME-WAIT is not seen here; it is seen in run 2, which
does the same three steps. The board had been running for 727 s when the
bind was refused; what it had done before the script began is not in the
log.

## Run 2: with the change (feb4f0f)

This log too names its firmware only by its label; the flash and the boot
of 23:31 are under "The request's text against the logs", item 1. What the
log itself shows is a firmware with the `web` command and the `web` log
lines of the change.

| Step | Log |
| --- | --- |
| before | `web: page wanted 0, listening 0 (asked now: 0) \| starts 0, tries 0, failed 0, starts after dropping closed connections 0 (dropped 0), listener lost 0` |
| first access point | `[   9.909] info  web      page server listening`; `GET http://192.168.4.1/ (first access point): 200 1936 in 0.040355 s` |
| the held request | `held GET: 2106 bytes read, the board closed its side first: yes (after 0.2 s)`; then `web: port 80 in the IP stack: listen 1, open 0, time-wait 1 (oldest 2 s), bound 0 \| all ports: open 0, time-wait 1` |
| access point off | `[  24.686] info  web      page server closed (port 80: listen 0, open 0, time-wait 1 (4 s), bound 0; heap 83988/47092)`; `web` after it: `listen 0, open 0, time-wait 1 (oldest 6 s)` |
| access point on again | `[ 32926][E][AsyncTCP.cpp:1499] begin(): bind error: -8`, then `[  32.937] warn  web      page server: start refused (port 80: listen 0, open 0, time-wait 1 (12 s), bound 0; heap 81136/49140); 1 closed connection(s) dropped, listening` |
| `web` after it | `web: page wanted 1, listening 1 (asked now: 1) \| starts 2, tries 2, failed 0, starts after dropping closed connections 1 (dropped 1), listener lost 0`; `web: port 80 in the IP stack: listen 1, open 0, time-wait 0 (oldest 0 s), bound 0 \| all ports: open 0, time-wait 0` |
| the page | `GET http://192.168.4.1/ (second access point): 200 1936 in 0.051353 s` |
| access point off | `[  43.911] info  web      page server closed (port 80: listen 0, open 0, time-wait 0 (0 s), bound 0; heap 84280/45044)` |
| the script's verdict | `first page 200 \| board closed the held GET first yes \| page after off/on 200` |

`web: no failed try since start` at every step. The four `web` entries of
the device's log (`GET /diagnostics`) are the four lines above with the
same times.

By `board-sequence.txt` section C this is the first outcome: the page
answers and the log has `start refused ... time-wait N ... dropped,
listening` before it.

## What the two runs show, and what they do not

Shown on the board, once on each firmware:

* After a connection that the board closed first, lwIP refuses the web
  server's next bind of port 80 with `ERR_USE` (both runs), while that
  connection is in TIME-WAIT on port 80 (run 2: `time-wait 1`, 12 s old at
  the refused start).
* Without the change the page then gets no answer.
* With the change the firmware notices that the start left the port closed,
  drops the one closed connection and listens (its line, 11 ms after the
  library's error line, ends in `listening`), and the page answers. The
  connection is gone from lwIP's list afterwards (`time-wait 0`).

Not shown, and not to be read into these logs:

* **That this is what happened in the full round** (`audit167.py`,
  `audit167w.py`, `qrcheck.py` in one start, about twelve minutes) in which
  the fault was first seen. That round was not run again, on either
  firmware.
* **A status socket or a browser as the connection left behind.**
  ADR-000228 names the status socket, which the server closes first. The
  runs made their TIME-WAIT connection with a held `GET /` instead. The
  browser session of the same evening on feb4f0f (below) ended with
  `page server closed (... time-wait 0 (0 s) ...)` and had no second start.
* **The retry** (a start that cannot be cleared is tried again every second,
  then every five). It cannot be provoked on the board once the removal
  works; it is shown on the host only
  (`listen_keeper_tries_again_until_the_port_opens_and_says_so`).
* **A screen without the address**, `network.page` or `wifi.page` being
  false while the access point is on. `web`, asked after the second start,
  already says `listening 1`, so no screen had anything to show. Host only
  (`sim_*_shows_no_address_while_the_page_does_not_answer`). The runs used
  the console's `wifi on` and `wifi off`, not the phone screen.
* **A real phone.** The PC's Wi-Fi was the phone.
* **The main loop's stack while a refused start is logged** (WORK-000131
  counts 832 bytes of frames for a `web` log line). Run 2 has no `tasks`
  reading. On feb4f0f the same evening `tasks` was read twice, in sessions
  without a refused start: 10,472 bytes of 16,384 never used after the
  touchscreen sequence and 10,664 after the browser session (below);
  `board-sequence.txt` gives 10,204 to 11,260 for the rounds before the
  change.
* **What the change costs in heap over a round.** The `wifi heap` and
  `heap F/B` figures are in the logs; the two runs differ in their
  libraries and in how long the board had been running (727 s and 33 s at
  the refused start), so they are not a before and after.
* **More than one run** on each of the two firmwares.

## The request's text against the logs

Every figure and quoted line that the request gives for the two runs is in
the logs as quoted (the request's "0.008 s" is `0.007592 s`, its "0.05 s"
`0.051353 s`). Four things need saying:

1. "flashed after a verified backup, `devtool.py boot` clean, ready: free
   heap 139,416 largest 57,332" is not in either of the two logs. The
   `ready:` line with those figures and `storage: LittleFS mounted` are in
   `boot-feb4f0f.log`, kept here. That log also has, before the banner, two
   lines `esp_core_dump_flash: No core dump partition found!` and two
   `i2cWrite(): i2c_master_transmit failed`, as the boot log of f39efa7 in
   `evidence/VER-000137/` has: "clean" means no backtrace and the two
   required lines, not that there is no error line. The flash itself was
   read in the scratch file `tmp/flash-feb4f0f.log` (sha256 `cbc5489f…427f`,
   not kept): env `cyd-i2c100`, AsyncTCP 3.4.5, `Wrote 2200736 bytes`,
   `Hash of data verified`, finished 23:31:32; 2,200,736 bytes is the size
   WORK-000131 gives for `firmware.bin` with the change, and the worktree it
   was built in (`tmp/flash-feb4f0f`) is at feb4f0f. The backup is the
   coordinator's statement: a 4,194,304-byte
   `hardware/backup/cyd-board-2026-12-06-before-feb4f0f-4MB.bin` of 23:29
   exists (that directory is not in git); no log of its reading was seen.
2. "So the cause is confirmed ... nothing listens": the refused bind is in
   the log of run 1; that nothing listened there is read from `curl`'s
   `000 0` after 7.6 ms, since that firmware cannot print its port. What is
   confirmed is the mechanism for a connection the board closed first, not
   which connection it was in the full round (above).
3. "a real browser ... opened the page from the phone screen and the page
   was live within 1 s": the log has `browser 0.2 open http://192.168.4.1/`,
   `0.8 websocket opened ws://192.168.4.1/ws`, `1.0 page is live (status
   connected)`, with the phone screen shown (`screen kiosk_phone`). The same
   session then had 11 requests answered with an error (ten `507`, not
   enough memory, and a `404` for the icon), one load that failed
   (`/api/v1/jobs`, connection reset) and ended `browser exit 1`. That is the subject of REQ-CHAT-20261206-014, not
   of this change; the page server's own lines of that session are one
   `page server listening` and one `page server closed` with `time-wait 0`.
   The log is kept, byte for byte the file the request names
   (`tmp/phonemem/phoneflow-stock-feb4f0f.log`), as
   `evidence/VER-000143/board-2026-12-06-phoneflow-stock-feb4f0f.log`
   (sha256 `b92a2bbc…b82f`).
4. "`tasks` read loopTask stack never used 10,472 after the touchscreen
   sequence": so in `tmp/phonemem/split-stock-feb4f0f.log`, kept as
   `evidence/VER-000143/board-2026-12-06-split-stock-feb4f0f.log` (sha256
   `6f41deed…945c`), line 161. The diagnostics saved in that session have
   two access point sessions, both started with `page server listening`
   and ended with `time-wait 0`.

## One statement of the earlier records that the logs correct

ADR-000228 and WORK-000131 say, as read from the code, that the library's
`log_e` in `AsyncServer::begin()` is compiled out in this build. It is not:
both firmwares printed `[E][AsyncTCP.cpp:1499] begin(): bind error: -8` on
the serial port. The rest of that reading stands: `begin()` returns nothing,
so the caller is not told, and before the change the firmware remembered
the call as a start. ADR-000228 has an addendum with this; WORK-000131 is a
completed record and is not changed.

## Not part of this request

The coordinating session ran the same script again on 2026-12-07 on the
working firmwares of REQ-CHAT-20261206-014, which contain the change. One of
those logs is kept by that request,
`evidence/VER-000147/board-2026-12-07-page-fix3-stock.log` (01:44:18): the
same three steps, `bind error: -8`, `start refused (... time-wait 1 (12 s)
...); 1 closed connection(s) dropped, listening`, the page 200 with 1,936
bytes in 0.055 s. Six more are scratch files (`tmp/memtest/audit167-page-fix*.log`)
of which only the first and the last line were read here; each ends `page
after off/on 200`. They are other firmwares than feb4f0f and are not this
record's evidence.
