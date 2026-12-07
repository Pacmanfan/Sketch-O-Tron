#!/usr/bin/env python3
"""Side-by-side figures of two board rounds (tmp/memtest/sdkround.sh): sdkcompare.py <labelA> <labelB>."""
import re, sys
A, B = sys.argv[1], sys.argv[2]
D = "/home/dev/Sketch-O-Tron/tmp/memtest/"


def text(name, label):
    try:
        return open(D + name % label, errors="replace").read()
    except OSError:
        return ""


def heap_after(t, title, nth=0):
    """free/largest/min of the first `heap free` line after the nth line containing `title`."""
    idx = [m.start() for m in re.finditer(re.escape(title), t)]
    if len(idx) <= nth:
        return None
    m = re.search(r"heap free (\d+) largest (\d+) min (\d+)", t[idx[nth]:])
    return tuple(int(x) for x in m.groups()) if m else None


def task(t, name, section):
    i = t.find(section)
    m = re.search(r"task %s\s+prio\s+\d+ core\s+-?\d+ stack never used (\d+)" % re.escape(name), t[i:] if i >= 0 else "")
    return int(m.group(1)) if m else None


rows = []


def add(what, a, b):
    rows.append((what, a, b))


def fmt(v):
    if v is None:
        return "-"
    if isinstance(v, tuple):
        return "/".join("%d" % x for x in v)
    return str(v)


ta, tb = text("audit167-%s.log", A), text("audit167-%s.log", B)
for lab, pat in (("ready: free heap (internal)", r"ready: free heap (\d+)"), ("ready: largest block", r"ready: free heap \d+, largest block (\d+)"),
                 ("ready: loop stack never used", r"loop stack never used (\d+)")):
    ma, mb = re.search(pat, ta), re.search(pat, tb)
    add(lab, int(ma.group(1)) if ma else None, int(mb.group(1)) if mb else None)


def bootstep(t, a, b):
    ma = re.search(r"boot heap: %s\s+free (\d+)" % a, t); mb = re.search(r"boot heap: %s\s+free (\d+)" % b, t)
    return int(ma.group(1)) - int(mb.group(1)) if ma and mb else None


add("card mount cost at start (littlefs -> card)", bootstep(ta, "littlefs", "card"), bootstep(tb, "littlefs", "card"))
add("idle, Wi-Fi off: free/largest/min", heap_after(ta, "-- idle"), heap_after(tb, "-- idle"))
add("access point on, 5 s", heap_after(ta, "-- access point on, 5 s"), heap_after(tb, "-- access point on, 5 s"))
for n in ("esp_timer", "sys_evt", "wifi", "async_tcp", "tiT", "loopTask", "Tmr Svc"):
    add("task %s never used (AP on)" % n, task(ta, n, "-- tasks, access point on"), task(tb, n, "-- tasks, access point on"))
add("access point off, +6 s", heap_after(ta, "-- access point off, +6 s"), heap_after(tb, "-- access point off, +6 s"))
add("after cycle 4", heap_after(ta, "-- after cycle 4"), heap_after(tb, "-- after cycle 4"))
wa, wb = text("audit167-w-%s.log", A), text("audit167-w-%s.log", B)
for lab, pat in (("status page 60 s: free", r"\+61 s heap free (\d+)"), ("status page 60 s: largest", r"\+61 s heap free \d+ largest (\d+)"),
                 ("GET / over Wi-Fi", r"GET / \(the page\): (\d+ \d+)"), ("download over Wi-Fi", r"GET /jobs/\S+: (\d+ \d+)"),
                 ("phone Lines (AP on): seconds", r"Lines \(AP on\)\s+ok\s+([\d.]+)s"), ("phone Lines (AP on): lowest free", r"Lines \(AP on\).*? min\s+(\d+)"),
                 ("phone Lines (AP on): movements", r"Lines \(AP on\).*? mov\s+(\d+)"), ("phone picture read at", r"Picture read at (\d+x\d+)"),
                 ("sd: most at once", r"most at once (\d+)")):
    ma, mb = re.search(pat, wa), re.search(pat, wb)
    add(lab, ma.group(1) if ma else None, mb.group(1) if mb else None)
add("after the upload", heap_after(wa, "-- after the upload"), heap_after(wb, "-- after the upload"))
add("Wi-Fi run: access point off, +6 s", heap_after(wa, "-- access point off, +6 s"), heap_after(wb, "-- access point off, +6 s"))
for n in ("wifi", "async_tcp", "tiT", "esp_timer", "sys_evt", "loopTask"):
    add("task %s never used (after upload+Lines)" % n, task(wa, n, "-- tasks, after the upload"), task(wb, n, "-- tasks, after the upload"))
qa, qb = text("audit167-qr-%s.log", A), text("audit167-qr-%s.log", B)
for lab, key in (("phone screen, nobody joined", "phone screen, nobody joined"), ("phone screen, joined", "round 1: joined"), ("phone screen, left (round 3)", "round 3: left")):
    def q(t):
        i = t.find(key)
        m = re.search(r"lvmem total \d+ free (\d+).*?heap free (\d+) largest (\d+) min (\d+)", t[i:] if i >= 0 else "")
        return "lv %s heap %s/%s/%s" % m.groups() if m else None
    add(lab, q(qa), q(qb))
la, lb = text("looksnew-%s.log", A), text("looksnew-%s.log", B)
for pic in ("Cat", "Pagoda", "Celtic Knot", "F-1 Jet"):
    for lk in ("Pattern", "Crosshatch", "Pattern (AP on)", "Crosshatch (AP on)"):
        pat = r"  %s\s+%s\s+ok\s+([\d.]+)s free\s+\d+ largest\s+\d+ min\s+(\d+) mov\s+(\d+)" % (re.escape(pic), re.escape(lk))
        ma, mb = re.search(pat, la), re.search(pat, lb)
        if ma or mb:
            add("%s %s: s / min free / moves" % (pic, lk), "%s / %s / %s" % ma.groups() if ma else None, "%s / %s / %s" % mb.groups() if mb else None)
for lab, pat in (("looks: lowest stack never used", None),):
    def low(t):
        v = [int(x) for x in re.findall(r"stack never used (\d+) of 12288", t)]
        return min(v) if v else None
    add(lab, low(la), low(lb))
for lab, t1, t2 in (("failed allocations (looks run)", la, lb),):
    ma, mb = re.search(r"failed_allocations (\d+)", t1), re.search(r"failed_allocations (\d+)", t2)
    add(lab, ma.group(1) if ma else None, mb.group(1) if mb else None)
for lab, name in (("trouble lines (audit167)", "audit167-%s.log"), ("trouble lines (Wi-Fi run)", "audit167-w-%s.log"), ("trouble lines (phone screen)", "audit167-qr-%s.log"), ("trouble lines (looks)", "looksnew-%s.log")):
    add(lab, len(re.findall(r"TROUBLE|!!|NOT JOINED|REFUSED|TIMEOUT", text(name, A))), len(re.findall(r"TROUBLE|!!|NOT JOINED|REFUSED|TIMEOUT", text(name, B))))
w = max(len(r[0]) for r in rows)
print("%-*s  %-30s  %-30s" % (w, "", A, B))
for what, a, b in rows:
    print("%-*s  %-30s  %-30s" % (w, what, fmt(a), fmt(b)))
