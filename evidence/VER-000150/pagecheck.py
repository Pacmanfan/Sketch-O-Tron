#!/usr/bin/env python3
"""Board check for REQ-CHAT-20261206-011 (SOT-NET-006, ADR-000228): does the page answer after the access
point was switched off and on while a connection that the board closed first is still in TIME-WAIT?

NOT RUN by its author (the board is the coordinator's). It only uses what audit167w.py and qrcheck.py use:
the console (`wifi on|off`, `web`, `api`), this PC's wlo1 as the phone (nmcli), curl. No restart, never
moves the machine, refuses when the board is in use. About 2 minutes.

    python3 tmp/pagefix/pagecheck.py <label>      -> tmp/memtest/audit167-page-<label>.log

What it does:
  1  wifi on, join, GET /                       -> 200 1936 on every firmware (the first start always binds)
  2  one connection the board closes first      -> a raw GET whose socket this PC keeps open for 3 s: the
     web server closes its side half a second after the answer, this PC's FIN comes second, lwIP keeps
     the connection in TIME-WAIT for 120 s. (curl closes first and leaves nothing: that is why the
     short sequences passed.)
  3  leave, wifi off, 5 s, wifi on, join, GET /
        firmware before the fix, if the cause is right:  000 0, at once (refused)
        this firmware:                                   200 1936, and the log has
            page server: start refused (port 80: listen 0, open 0, time-wait 1 (.. s), bound 0; heap ../..); 1 closed connection(s) dropped, listening
  `web` is printed at each step (this firmware only; an older one answers with its list of commands).

Reading the result:
  step 3 answers 200 and the log has "start refused ... time-wait" -> cause confirmed, fix works
  step 3 answers 200 without that line, `web` after step 2 showed time-wait 0 -> nothing was left in
        TIME-WAIT this time: not a test of the cause (say so; the "closed" line shows the count)
  step 3 fails -> the cause is another one, or the fix does not hold: the `web` lines after it say
        whether anything listens (first line, and `listen` in the third) and what the port holds
"""
import socket, subprocess, sys, time
sys.path.insert(0, "/home/dev/Sketch-O-Tron/firmware"); sys.path.insert(0, "/home/dev/Sketch-O-Tron/tmp/memtest")
LABEL = sys.argv[1] if len(sys.argv) > 1 else "run"
busy = subprocess.run([sys.executable, "/home/dev/Sketch-O-Tron/firmware/devtool.py", "busy"], capture_output=True, text=True)
if busy.returncode != 0:
    sys.exit("the board is not idle (%s). Nothing was done." % busy.stdout.strip()[-160:])
sys.argv = [sys.argv[0], "page-" + LABEL]        # audit167 names its log "audit167-<label>"
import audit167 as a                             # noqa: E402
from audit167 import say, frag, devtool          # noqa: E402

d = devtool.Device()
URL = "http://192.168.4.1/"


def show(command, seconds=2.0, until=None):
    """A console command; every line of its reply, and any log line that came with it, goes to the log."""
    for ln in frag.lines(d, command, until=until, seconds=seconds):
        if ln.strip():
            say("    " + ln.strip()[:260])


def web(title):
    say("  -- web, %s" % title)
    show("web", seconds=1.5)


def wifi(on):
    say("  -- wifi %s" % ("on" if on else "off"))
    show("wifi on" if on else "wifi off", seconds=20, until="wifi: access point")
    for ln in d.read_for(1.5).split("\n"):       # the log line written on the main loop's next pass ("page server closed")
        if ln.strip():
            say("    " + ln.strip()[:260])


def page(title):
    got = a.curl(["-o", "/dev/null", "-w", "%{http_code} %{size_download} in %{time_total} s", URL], timeout=10)
    text = got.stdout.decode(errors="replace")
    say("  GET %s (%s): %s" % (URL, title, text))
    return text.startswith("200")


def hold_until_the_board_closes():
    """A GET whose socket stays open on this side: the board answers, then closes first."""
    try:
        s = socket.create_connection(("192.168.4.1", 80), timeout=10)
        s.sendall(b"GET / HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n")
        s.settimeout(8)
        got, closed_by_board, t0 = 0, False, time.time()
        while time.time() - t0 < 8:
            try:
                chunk = s.recv(65536)
            except socket.timeout:
                break
            if not chunk:
                closed_by_board = True           # the board's FIN, while this side is still open
                break
            got += len(chunk)
        say("  held GET: %d bytes read, the board closed its side first: %s (after %.1f s)" % (
            got, "yes" if closed_by_board else "NO", time.time() - t0))
        time.sleep(0.5)
        s.close()                                # this side's FIN second: TIME-WAIT on the board
        return closed_by_board
    except Exception as e:   # noqa: BLE001
        say("  held GET failed: %s" % e)
        return False


say("== pagecheck %s %s (no restart)" % (LABEL, time.strftime("%Y-%m-%d %H:%M:%S")))
web("before")
_, ssid = a.stored_ap(d)
first = again = held = False
try:
    say("1 the first access point: the page")
    wifi(True)
    web("access point on")
    if a.join(ssid):
        first = page("first access point")
        say("2 a connection the board closes first")
        held = hold_until_the_board_closes()
        time.sleep(1.0)
        web("after the held GET (time-wait 1 expected)")
    a.leave()
    wifi(False)
    web("access point off (the log line 'page server closed' says what is left)")
    time.sleep(5)
    say("3 the access point again, inside the two minutes")
    wifi(True)
    web("access point on again")
    if a.join(ssid):
        again = page("second access point")
        web("after the second page load")
finally:
    a.leave()
    subprocess.run(["nmcli", "connection", "up", "NexusPoint"], capture_output=True)
wifi(False)
web("at the end")
c, diag = d.api("GET", "/diagnostics", timeout=20)
entries = diag.get("log", []) if isinstance(diag, dict) else []
say("  -- the log's `web` lines (GET /diagnostics, the last %d entries):" % len(entries))
for e in entries:
    if isinstance(e, dict) and e.get("tag") == "web":
        say("    [%9.3f] %-5s %s" % (e.get("time_ms", 0) / 1000.0, e.get("level"), e.get("message")))
for ln in d.trouble():
    say("TROUBLE:", ln[:600])
d.s.close()
say("== first page %s | board closed the held GET first %s | page after off/on %s" % (
    "200" if first else "FAILED", "yes" if held else "no", "200" if again else "FAILED"))
sys.exit(0 if (first and again) else 1)
