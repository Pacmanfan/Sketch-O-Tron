#!/usr/bin/env python3
"""The board check of docs/audits/look-settings-evaluation.md section 7 (ccff5aa): Pattern and Crosshatch with
exactly the touchscreen looks' values (core/image/looks.cpp), on Cat, Pagoda, Celtic Knot and F-1 Jet.
One reset, Wi-Fi off; then F-1 Jet in both looks with the access point on. Converts only; never moves.
Logs: time, movements, the drawing-time estimate, the sot-process stack line, lowest free heap, restarts.
Usage: looksnew.py <label>   -> tmp/memtest/looksnew-<label>.log"""
import json, sys, time
sys.path.insert(0, "/home/dev/Sketch-O-Tron/firmware"); sys.path.insert(0, "/home/dev/Sketch-O-Tron/tmp/memtest")
LABEL = sys.argv[1] if len(sys.argv) > 1 else "run"
sys.argv = [sys.argv[0], "looksnew-" + LABEL]
import memtest, frag  # noqa: E402
from memtest import fresh, say, row  # noqa: E402

PATTERN = {"bayer_size": 1, "raster_spacing": 3, "contrast": 10, "bayer_spread": 70, "raster_amplitude": 100}
CROSSHATCH = {"hatch_angle": 0, "hatch_tone": 60, "hatch_layers": 3, "hatch_spacing": 4}


def look(d, name):
    if name == "Pattern":
        c, p = d.api("GET", "/conversion/params", timeout=20)
        s = dict(PATTERN, algorithm=[a["key"] for a in p["algorithms"]].index("bayer"),
                 style=[x["key"] for x in p["styles"]].index("raster"))
        return d.api("PUT", "/workspace/settings", s)
    c, r = d.api("POST", "/workspace/profile", {"name": "Portrait"})
    if c != 200:
        return c, r
    return d.api("PUT", "/workspace/settings", CROSSHATCH)


def convert(d, pic, name, tag=""):
    mark = len(getattr(d, "raw", b""))
    c, r = look(d, name)
    if c != 200:
        say("  %s %s: look refused %s %s" % (pic, name, c, json.dumps(r)[:160])); return
    want = PATTERN if name == "Pattern" else CROSSHATCH
    got = (r or {}).get("settings", r) if isinstance(r, dict) else {}
    wrong = {k: got.get(k) for k, v in want.items() if isinstance(got, dict) and got.get(k) != v}
    c2, r2 = d.api("POST", "/workspace/convert", {"path": True})
    if c2 != 202:
        say("  %s %s%s: REFUSED %s %s" % (pic, name, tag, c2, json.dumps(r2)[:160])); return
    ws, secs = d.wait_processing(400)
    res = {"result": "ok", "secs": secs, "heap": d.heap()}
    if ws is None:
        res["result"] = "TIMEOUT"
    elif ws.get("error"):
        res["result"] = "ERROR " + ws["error"].get("message", "")[:100]
    else:
        p = ws.get("path") or {}
        res["movements"] = p.get("movements"); res["note"] = ws.get("note", "")
        say("    path: %s" % json.dumps({k: p.get(k) for k in p if k != "points"})[:300])
    row(pic, name + tag, res)
    if wrong:
        say("    !! settings not as the look's: %s" % wrong)
    frag.conversion_lines(d, mark)
    raw = getattr(d, "raw", b"")[mark:].decode("utf-8", "replace")
    if any(k in raw for k in ("rst:0x", "Backtrace", "Guru", "Sketch-O-Tron 1.0.0 on")):
        say("  !! RESTART / CRASH during %s %s" % (pic, name))
        for ln in raw.split("\n"):
            if any(k in ln for k in ("Backtrace", "Guru", "rst:0x", "overflow")):
                say("    " + ln.strip()[:700])
    for ln in frag.lines(d, "tasks", seconds=1.5):
        if "sot-process" in ln:
            say("    tasks: " + ln.strip())


def main():
    d, ready = fresh()
    say("== looksnew %s %s" % (LABEL, time.strftime("%Y-%m-%d %H:%M:%S")), " | ".join(ready))
    arts = {a["name"]: a for a in d.api("GET", "/artworks")[1]["artworks"]}
    for pic in ("Cat", "Pagoda", "Celtic Knot", "F-1 Jet"):
        d.api("POST", "/workspace/select", {"artwork_id": arts[pic]["id"]})
        for lk in ("Pattern", "Crosshatch"):
            convert(d, pic, lk)
    active, h = memtest.ap(d, True); say("  AP on:", active, h)
    d.api("POST", "/workspace/select", {"artwork_id": arts["F-1 Jet"]["id"]})
    for lk in ("Pattern", "Crosshatch"):
        convert(d, "F-1 Jet", lk, " (AP on)")
    active, h = memtest.ap(d, False); say("  AP off:", active, h)
    d.api("POST", "/job/clear", timeout=20)
    rt = d.api("GET", "/diagnostics", timeout=20)[1].get("runtime", {})
    say("  failed_allocations", rt.get("failed_allocations"), "last", rt.get("last_failed_size"))
    for ln in d.trouble():
        say("TROUBLE:", ln[:700])
    d.s.close()
    say("== done")


if __name__ == "__main__":
    main()
