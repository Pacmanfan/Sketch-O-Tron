#!/usr/bin/env python3
"""REQ-CHAT-20261206-013: is the free heap really about 7 KB for a moment when `min` says so?

A variant of tmp/memtest/apdip.py for a firmware with `heap watch on` (this request's):
F-1 Jet, the looks in ORDER (default Pattern, Crosshatch) with the access point on, nobody
joined, on N fresh starts. Converts only; never moves.

RESTARTS THE BOARD at every start. It asks first (`firmware/devtool.py busy`, through
memtest.fresh()) and does nothing when the board is in use or does not answer. The check
cannot see a person at the touchscreen or a phone on the page: run it only when the board
has been handed over.

    ~/.platformio/penv/bin/python tmp/heapmin/heapmin.py <label> [n=5] [Pattern,Crosshatch]
        -> tmp/heapmin/heapmin-<label>.log

What it writes for every conversion:
  * each period the firmware measured, in order (before, start, arena, read, the pipeline's
    stages, store), with the figure the firmware reads for it (every heap region's own lowest
    point in that period, added up) and, per region, that lowest point and what was free at
    the period's end;
  * `one region moved`: one region went below what it had when the period began and the
    others had at its end what they had at its start. Then the period's figure is what
    really was free at one moment, not only a sum. `one region dipped`: the others did not
    go lower but changed. `<n> regions dipped`: the figure may add up different moments;
  * `as before this change`: the figure the firmware of before would have had for the time
    it had no mark in (from the end of the last stage of one conversion to the first stage
    of the next: store, before, start, arena, read as ONE period), from the same readings:
    per region the lowest of those periods, added up.

Reading it (the last line of each conversion says it too):
  * `as before` low (about 7 KB) while every period's own figure is well above it: the
    low figure was a sum of different moments. Free memory was never below the lowest
    period figure, because a period's figure is never above what was free in it.
  * a period's own figure is that low and the period is `one region moved`: memory really
    was that low for a moment, in that period.
  * a period's own figure is that low and several regions dipped in it: not decided; that
    period needs a mark inside it.
"""
import os
import re
import sys
import time

sys.path.insert(0, "/home/dev/Sketch-O-Tron/firmware")
sys.path.insert(0, "/home/dev/Sketch-O-Tron/tmp/memtest")
HERE = os.path.dirname(os.path.abspath(__file__))
LABEL = sys.argv[1] if len(sys.argv) > 1 else "run"
N = int(sys.argv[2]) if len(sys.argv) > 2 else 5
ORDER = sys.argv[3].split(",") if len(sys.argv) > 3 else ["Pattern", "Crosshatch"]
sys.argv = [sys.argv[0], "heapmin-" + LABEL]
import memtest  # noqa: E402  (opens tmp/memtest/heapmin-<label>.log; replaced below)
import frag  # noqa: E402     (sets memtest.OUT again: replaced below)
import looksnew  # noqa: E402
from memtest import fresh, say  # noqa: E402

memtest.OUT.close()
memtest.OUT = open(os.path.join(HERE, "heapmin-%s.log" % LABEL), "w")
_theirs = os.path.join("/home/dev/Sketch-O-Tron/tmp/memtest", "heapmin-%s.log" % LABEL)
if os.path.isfile(_theirs) and os.path.getsize(_theirs) == 0:
    os.remove(_theirs)   # the empty log the imported scripts opened for themselves

PERIOD = re.compile(r"heap period (\S+): read (\d+), lowest((?: \d+)+) \| free((?: \d+)+)")


def heap(d, title):
    """The console's `heap`: its first line, where `min` was read, and the last conversion's periods."""
    ls = [l.strip() for l in frag.lines(d, "heap", seconds=1.5)]
    top = [l for l in ls if l.startswith("heap free")]
    where = [l for l in ls if l.startswith("min read")]
    st = ["%s %s" % (l.split()[2], l.split()[5].rstrip(",")) for l in ls if l.startswith("last conversion")]
    say("  %-26s %s | %s" % (title, top[0].split("|")[0].strip() if top else "?", where[0] if where else "(no `min read` line: not this request's firmware)"))
    if st:
        say("  %-26s periods: %s" % ("", "  ".join(st)))
    return top[0] if top else ""


def regions(d, title):
    """`heap regions`: what is free in every region now and its lowest point in the running period."""
    ls = [l.strip() for l in frag.lines(d, "heap regions", until="heap regions end", seconds=3)]
    rows = [l for l in ls if l.startswith(("heap regions:", "region "))]
    for l in rows:
        say("  %-26s %s" % (title, l))
        title = ""


def convert_and_listen(d, timeout=240):
    """Starts the conversion and reads everything the board prints until its task has ended
    (`sot-process: stack never used`). No command is sent meanwhile: devtool's cmd() throws
    the input away before each command, and the periods' lines would go with it."""
    d.s.reset_input_buffer()
    d.s.write(b'api POST /workspace/convert {"path":true}\n')
    end, buf = time.time() + timeout, b""
    while time.time() < end and b"sot-process: stack never used" not in buf:
        chunk = d.s.read(4096)
        buf += chunk
        d.raw = (d.raw + chunk)[-200000:]
        answer = re.search(rb"^(\d{3}) [^\n]*\n", buf, re.M)
        if answer and answer.group(1) != b"202":
            break   # not accepted: no task will run
    time.sleep(0.3)
    buf += d.s.read(4096)
    return [ln.rstrip() for ln in buf.decode("utf-8", "replace").split("\n")]


def periods_of(lines):
    out = []
    for ln in lines:
        m = PERIOD.search(ln)
        if m:
            out.append({"name": m.group(1), "read": int(m.group(2)), "low": [int(x) for x in m.group(3).split()], "free": [int(x) for x in m.group(4).split()]})
    return out


def summed(group):
    """Several periods read as one: per region the lowest of them, added up."""
    if not group:
        return None
    n = min(len(p["low"]) for p in group)
    return sum(min(p["low"][i] for p in group) for i in range(n))


def report(look, periods, before_free, tail):
    """`before_free`: every region's free bytes when the first of these periods began (None: not known).
    `tail`: the last conversion's `store` period and what ran after it, to be read with this one's start."""
    if not periods:
        say("    !! no `heap period` lines were read for %s: is the watch on, and is this the request's firmware?" % look)
        return None
    prev_free = before_free
    lowest = None
    for p in periods:
        own = p["read"]   # the firmware's own figure for the period; the regions are read just before it
        if sum(p["low"]) != own:
            kind_note = "  (!! the regions add up to %d: something was allocated between the two readings)" % sum(p["low"])
        else:
            kind_note = ""
        kind = ""
        if prev_free is not None:
            n = min(len(prev_free), len(p["low"]))
            dipped = [i for i in range(n) if p["low"][i] < prev_free[i]]
            still = all(p["free"][i] == prev_free[i] for i in range(n) if i not in dipped)
            kind = ("%d regions dipped" % len(dipped) if len(dipped) > 1 else "no region dipped" if not dipped
                    else "one region moved" if still else "one region dipped")
        say("    %-9s %6d  %-18s lowest %s | free at its end %s%s" % (p["name"], own, kind, " ".join("%5d" % x for x in p["low"]), " ".join("%5d" % x for x in p["free"]), kind_note))
        if lowest is None or own < lowest[0]:
            lowest = (own, p["name"], kind)
        prev_free = p["free"]
    # What had no mark before this change: everything up to the pipeline's first stage, with
    # the end of the conversion before it.
    head = []
    for p in periods:
        if p["name"] == "frame":
            break
        head.append(p)
    old = summed(tail + head)
    say("    as before this change, the time without a mark (%s) read as one period: %s" % (
        " + ".join([p["name"] for p in tail] + [p["name"] for p in head]), old))
    say("    => %s: lowest period %d (%s%s); the same time as one period %s" % (look, lowest[0], lowest[1], ", " + lowest[2] if lowest[2] else "", old))
    return lowest


for i in range(1, N + 1):
    d, ready = fresh()
    say("== start %d of %d  %s" % (i, N, time.strftime("%H:%M:%S")))
    for ln in ready:
        say("  " + ln[:200])
    arts = {a["name"]: a for a in d.api("GET", "/artworks")[1]["artworks"]}
    d.api("POST", "/workspace/select", {"artwork_id": arts["F-1 Jet"]["id"]})
    heap(d, "idle, Wi-Fi off")
    answer = d.cmd("heap watch on", accept=lambda ln: ln.startswith("heap watch"))
    say("  %s" % (answer or "!! no answer to `heap watch on`: not this request's firmware"))
    heap(d, "watch on")   # the watch keeps nothing: the figures are the line above's
    memtest.ap(d, True)
    time.sleep(3)
    heap(d, "access point on")
    tail = []
    for lk in ORDER:
        c, r = looksnew.look(d, lk)
        heap(d, "%s: look set" % lk)
        regions(d, "before %s" % lk)
        lines = convert_and_listen(d)
        ws, secs = d.wait_processing(60)
        ok = ws is not None and not ws.get("error")
        say("  %s: converted (%s) in the lines read: %d" % (lk, "ok %s mov" % (ws.get("path") or {}).get("movements") if ok else "NOT OK %s" % (ws or {}).get("error"), len(lines)))
        for ln in lines:
            if any(k in ln for k in ("conversion heap", "sot-process", "Scratch arena", "No scratch arena", "Converting again", "Picture read at")):
                say("    serial: " + ln.strip()[:260])
        periods = periods_of(lines)
        report(lk, periods, tail[0]["free"] if tail else None, tail)
        heap(d, "%s: after it" % lk)
        regions(d, "after %s" % lk)
        # For the next conversion: this one's `store`. What runs from the task's end to the
        # next task's start is the next conversion's `before`.
        tail = [p for p in periods if p["name"] == "store"][-1:]
    memtest.ap(d, False)
    d.api("POST", "/job/clear", timeout=20)
    time.sleep(2)
    heap(d, "access point off")
    d.cmd("heap watch off", accept=lambda ln: ln.startswith("heap watch"))
    for ln in d.trouble():
        say("TROUBLE:", ln[:300])
    d.s.close()
say("== done")
