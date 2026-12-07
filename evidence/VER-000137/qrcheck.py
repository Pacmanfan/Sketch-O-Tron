#!/usr/bin/env python3
"""Board check of 097e104 (REQ-CHAT-20261206-005): the simple mode's phone screen shows the Wi-Fi join code
until a station has joined, then the address code. This PC's wlo1 is the "phone". No restart, never moves.
Reads where / lvmem / heap / status.network in each state; 3 join/leave rounds.
    python3 tmp/memtest/qrcheck.py <label>   -> tmp/memtest/audit167-qr-<label>.log"""
import json, subprocess, sys, time
sys.path.insert(0, "/home/dev/Sketch-O-Tron/firmware"); sys.path.insert(0, "/home/dev/Sketch-O-Tron/tmp/memtest")
LABEL = sys.argv[1] if len(sys.argv) > 1 else "run"
busy = subprocess.run([sys.executable, "/home/dev/Sketch-O-Tron/firmware/devtool.py", "busy"], capture_output=True, text=True)
if busy.returncode != 0:
    sys.exit("the board is not idle (%s). Nothing was done." % busy.stdout.strip()[-160:])
sys.argv = [sys.argv[0], "qr-" + LABEL]
import audit167 as a                             # noqa: E402
from audit167 import say, frag, devtool          # noqa: E402

d = devtool.Device()


def net():
    c, s = d.api("GET", "/status", timeout=20)
    return (s or {}).get("network", {}) if isinstance(s, dict) else {}


def state(title):
    n = net()
    lv = " | ".join(l.strip() for l in frag.lines(d, "lvmem", seconds=1.2) if "lvmem" in l)
    wh = " | ".join(l.strip() for l in frag.lines(d, "where", seconds=1.0) if "screen" in l)
    h = d.heap()
    say("  %-34s %s | %s | heap free %s largest %s min %s | AP active %s clients %s address %s" % (
        title, wh, lv, h.get("free"), h.get("largest"), h.get("min"), n.get("active"), n.get("clients"), n.get("address")))
    return n


def wait_clients(want, secs):
    t0 = time.time()
    while time.time() - t0 < secs:
        if net().get("clients") == want:
            return time.time() - t0
        time.sleep(0.5)
    return None


say("== qrcheck %s %s" % (LABEL, time.strftime("%Y-%m-%d %H:%M:%S")))
state("before (start screen)")
frag.lines(d, "screen 15", seconds=1.5)
time.sleep(4)
n = state("phone screen, nobody joined")
ssid = n.get("ssid") or "Sketch-O-Tron"
try:
    for rnd in (1, 2, 3):
        ok = a.join(ssid, tries=10)
        if not ok:
            break
        t = wait_clients(1, 10)
        say("  round %d: station seen by the board after %s s" % (rnd, "%.1f" % t if t is not None else "NEVER (10 s)"))
        time.sleep(1.0)
        state("round %d: joined" % rnd)
        if rnd == 1:
            got = a.curl(["-o", "/dev/null", "-w", "%{http_code} %{size_download}", "http://192.168.4.1/"], timeout=30)
            say("  GET http://192.168.4.1/ : %s" % got.stdout.decode(errors="replace"))
            state("round 1: after the page load")
        a.leave()
        t = wait_clients(0, 30)
        say("  round %d: station gone for the board after %s s" % (rnd, "%.1f" % t if t is not None else "NOT within 30 s"))
        time.sleep(1.0)
        state("round %d: left" % rnd)
finally:
    a.leave()
    subprocess.run(["nmcli", "connection", "up", "NexusPoint"], capture_output=True)
frag.lines(d, "screen 14", seconds=1.5)
time.sleep(4)
state("back on the picture screen")
time.sleep(4)
state("+4 s")
for ln in d.trouble():
    say("TROUBLE:", ln[:700])
d.s.close()
say("== done")
