#!/usr/bin/env python3
"""REQ-CHAT-20261205-017 design stage: runs prototype experiments (see proto.py).

    python3 tmp/req017/run.py <experiment> [--ids a,b] [--jobs N]

Each experiment writes tmp/req017/results/<experiment>.tsv (one row per picture and
configuration) and prints the means per configuration. PROTOTYPE ESTIMATES.
"""
import argparse
import json
import math
import os
import sys
import time
import traceback
from concurrent.futures import ProcessPoolExecutor

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import proto as P  # noqa: E402
import rules as R  # noqa: E402

RES = os.path.join(P.TMP, "results")
RUNS = os.path.join(P.TMP, "runs")
KS = [160 / 519, 0.5, 0.75, 1.0, 1.5, 2.0]


def kname(K):
    return f"{K:.3f}"


def experiment(name, pics, chosen):
    """Returns a list of (config label, K, source, params or callable, opt)."""
    cfgs = []
    if name == "resolution":
        for K in KS:
            cfgs.append((f"K{kname(K)}", K, "orig", "chosen", {}))
    elif name == "input":
        for K in [0.75, 1.0]:
            for src in ["store", "store_nn", "jpg320", "jpg480", "jpg640"]:
                cfgs.append((f"K{kname(K)}-{src}", K, src, "chosen", {}))
        cfgs.append((f"K{kname(160 / 519)}-store", 160 / 519, "store", "chosen", {}))
    elif name == "rules":
        for K in [0.75, 1.0]:
            for rule in R.RULES:
                cfgs.append((f"K{kname(K)}-{rule}", K, "orig", rule, {}))
    elif name == "rules2":
        for K in [0.75, 1.0]:
            for rule in ["otsu_thick_ink", "otsu_ink"]:
                cfgs.append((f"K{kname(K)}-{rule}", K, "orig", rule, {}))
    elif name == "rules_store":
        for K in [0.75, 1.0]:
            for rule in ["auto"]:
                cfgs.append((f"K{kname(K)}-{rule}-store", K, "store", rule, {}))
                cfgs.append((f"K{kname(K)}-{rule}-jpg480", K, "jpg480", rule, {}))
    elif name.startswith("subst"):
        K = float(name.split("@")[1]) if "@" in name else 1.0
        base = [("pc", {})]
        subs = [
            ("blur_q8", {"blur": "q8"}),
            ("blur_q16", {"blur": "q16"}),
            ("open_bitset", {"open": "bitset"}),
            ("open_square", {"open": "square"}),
            ("speck_fill", {"speck": "fill"}),
            ("trace_bitset", {"trace": "bitset"}),
            ("contour_boundary", {"contour": "boundary", "trace": "bitset"}),
            ("hatch_stream", {"hatch": "stream"}),
            ("hatch_runs", {"hatch": "runs"}),
            ("all_device", {"blur": "q16", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream"}),
        ]
        for lab, opt in base + subs:
            cfgs.append((f"K{kname(K)}-{lab}", K, "orig", "chosen", opt))
    elif name.startswith("route"):
        K = float(name.split("@")[1]) if "@" in name else 1.0
        for lab, opt in [("postman", {"route": "postman"}), ("postman_noseg", {"route": "postman_noseg"}),
                         ("greedy", {"route": "greedy"}), ("greedy_seg", {"route": "greedy_seg"}), ("device", {"route": "device"})]:
            cfgs.append((f"K{kname(K)}-{lab}", K, "orig", "chosen", opt))
    elif name.startswith("tiles"):
        K = float(name.split("@")[1]) if "@" in name else 1.0
        for lab in ["postmanp4", "postmanp2", "tiled4096", "tiled2048", "tiled1024", "tiled512", "tiled256", "tiled1024p4", "tiled512p4", "tiled512p2"]:
            cfgs.append((f"K{kname(K)}-{lab}", K, "orig", "chosen", {"route": lab}))
    elif name.startswith("inkgrid"):
        K = float(name.split("@")[1]) if "@" in name else 1.0
        for c in [0, 2, 4, 8]:
            cfgs.append((f"K{kname(K)}-tiled1024p4-grid{c}", K, "orig", "chosen", {"route": "tiled1024p4", "inkgrid": c}))
    elif name == "tone_k":
        dev = {"blur": "q16", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "inkgrid": 2}
        for K in [160 / 519, 0.5, 0.625, 0.75, 1.0, 1.25]:
            for src in ["store", "orig"]:
                for route in ["tiled1024p4", "postman_noseg"]:
                    o = dict(dev)
                    o["route"] = route
                    if route == "postman_noseg":
                        o.pop("inkgrid")
                    cfgs.append((f"K{kname(K)}-{src}-median_tone-{route}", K, src, "median_tone", o))
    elif name.startswith("tonedef"):
        K = float(name.split("@")[1]) if "@" in name else 1.0
        dev = {"blur": "q16", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "inkgrid": 2, "route": "tiled1024p4"}
        for v in ["toneA", "toneB", "toneC", "toneD", "toneE", "toneF", "toneG", "toneH"]:
            cfgs.append((f"K{kname(K)}-store-{v}", K, "store", v, dev))
    elif name == "srcblur":
        dev = {"blur": "q16", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "inkgrid": 2, "route": "tiled1024p4"}
        for K in [0.5, 0.75, 1.0]:
            for sb in [False, True]:
                o = dict(dev)
                o["srcblur"] = sb
                cfgs.append((f"K{kname(K)}-store-toneA-{'srcblur' if sb else 'workblur'}", K, "store", "toneA", o))
                if sb:
                    o2 = dict(o)
                    o2["blur"] = "q8"
                    cfgs.append((f"K{kname(K)}-store-toneA-srcblur-q8", K, "store", "toneA", o2))
                    o3 = dict(o)
                    o3["route"] = "tiled512p2"
                    cfgs.append((f"K{kname(K)}-store-toneA-srcblur-t512", K, "store", "toneA", o3))
    elif name == "rfinal":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True}
        for K in [0.75, 1.0]:
            for route, grid in [("postman_noseg", 0), ("tiled2048p4", 2), ("tiled1024p4", 2), ("tiled512p2", 2), ("greedy", 2), ("device", 0)]:
                o = dict(dev)
                o["route"] = route
                if grid:
                    o["inkgrid"] = grid
                cfgs.append((f"K{kname(K)}-store-toneA-{route}", K, "store", "toneA", o))
    elif name == "frame":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True, "inkgrid": 2}
        for K in [0.75, 1.0]:
            for src in ["store", "frame"]:
                for route in ["tiled2048p4", "tiled1024p4", "tiled512p2"]:
                    o = dict(dev)
                    o["route"] = route
                    cfgs.append((f"K{kname(K)}-{src}-toneA-{route}", K, src, "toneA", o))
    elif name == "frame112":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True, "inkgrid": 2}
        for K in [0.5, 0.75, 1.0]:
            o = dict(dev)
            o["route"] = "tiled1024p4"
            cfgs.append((f"K{kname(K)}-frame112-toneA-tiled1024p4", K, "frame112", "toneA", o))
        for K in [0.5]:
            for route in ["tiled1024p4", "tiled512p2"]:
                o = dict(dev)
                o["route"] = route
                cfgs.append((f"K{kname(K)}-frame-toneA-{route}", K, "frame", "toneA", o))
    elif name == "island":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True, "inkgrid": 2, "route": "tiled1024p4"}
        for v in ["toneA", "toneI3", "toneI4", "toneI6"]:
            cfgs.append((f"K1.000-frame-{v}", 1.0, "frame", v, dev))
    elif name == "caps":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True, "inkgrid": 2}
        for K, routes in [(1.0, ["tiled2048p4", "tiled1536p4", "tiled384p2", "tiled256p2", "postman_noseg"]), (0.75, ["tiled1024p4", "tiled384p2", "tiled256p2", "postman_noseg"])]:
            for route in routes:
                o = dict(dev)
                o["route"] = route
                cfgs.append((f"K{kname(K)}-frame-toneA-{route}", K, "frame", "toneA", o))
        o = dict(dev)
        o["route"] = "tiled384p2"
        o["inkgrid"] = 4
        cfgs.append((f"K0.750-frame-toneA-tiled384p2-grid4", 0.75, "frame", "toneA", o))
        o = dict(dev)
        o["route"] = "device"
        cfgs.append((f"K1.000-frame-toneA-device", 1.0, "frame", "toneA", o))
    elif name == "tiers":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True}
        for K, route, grid in [(1.0, "tiled1024p4", 2), (1.0, "tiled384p2", 2), (0.75, "tiled384p2", 4), (0.5, "tiled256p2", 4)]:
            o = dict(dev)
            o["route"] = route
            o["inkgrid"] = grid
            cfgs.append((f"K{kname(K)}-frame-toneA-{route}-grid{grid}", K, "frame", "toneA", o))
    elif name == "tiers_low":
        dev = {"blur": "q8", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "srcblur": True}
        for K, route, grid in [(0.5, "tiled128p2", 4), (0.308, "tiled128p2", 4), (0.308, "tiled64p2", 8)]:
            o = dict(dev)
            o["route"] = route
            o["inkgrid"] = grid
            cfgs.append((f"K{kname(K)}-frame-toneA-{route}-grid{grid}", K, "frame", "toneA", o))
    elif name == "final":
        # the proposed device configuration, end to end
        dev = {"blur": "q16", "open": "bitset", "speck": "fill", "trace": "bitset", "contour": "boundary", "hatch": "stream", "inkgrid": 2}
        for K in [0.75, 1.0]:
            for src in ["orig", "jpg480", "store"]:
                for rule in ["chosen", "median_tone", "otsu_ink"]:
                    for route in ["tiled1024p4", "tiled512p2"]:
                        o = dict(dev)
                        o["route"] = route
                        cfgs.append((f"K{kname(K)}-{src}-{rule}-{route}", K, src, rule, o))
    else:
        raise SystemExit(f"unknown experiment {name}")
    return cfgs


def run_job(job):
    try:
        return job["svg"], P.make(job), None
    except Exception:
        return job["svg"], None, traceback.format_exc()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("experiment")
    ap.add_argument("--ids", default="")
    ap.add_argument("--jobs", type=int, default=14)
    ap.add_argument("--only", default="", help="config labels to run (comma)")
    args = ap.parse_args()
    pics = P.pictures()
    if args.ids:
        keep = set(args.ids.split(","))
        pics = [p for p in pics if p[0] in keep]
    chosen = P.chosen_params()
    cfgs = experiment(args.experiment, pics, chosen)
    if args.only:
        keep = set(args.only.split(","))
        cfgs = [c for c in cfgs if c[0] in keep]
    work = os.path.join(RUNS, args.experiment)
    jobs = []
    for lab, K, src, rule, opt in cfgs:
        for pid, path in pics:
            d = os.path.join(work, pid)
            os.makedirs(d, exist_ok=True)
            params = chosen[pid]
            jobs.append({"pid": pid, "src": path, "K": K, "source": src, "params": params, "opt": opt,
                         "svg": os.path.join(d, f"{lab}.svg"), "label": lab, "rule": rule})
    t0 = time.time()
    results = {}
    # the slowest first
    jobs.sort(key=lambda j: -j["K"])
    with ProcessPoolExecutor(max_workers=args.jobs) as ex:
        for svg, st, err in ex.map(run_job, jobs, chunksize=1):
            results[svg] = (st, err)
            if err:
                print("FAILED", svg, err.strip().split("\n")[-1], flush=True)
    print(f"made {len(jobs)} drawings in {time.time() - t0:.0f} s", flush=True)
    ok = [j for j in jobs if results[j["svg"]][0] is not None]
    rows = P.score([(j["svg"], j["src"]) for j in ok], work)
    os.makedirs(RES, exist_ok=True)
    out = os.path.join(RES, f"{args.experiment}.tsv")
    cols = ["label", "pid", "K", "source", "rule", "accuracy", "precision", "recall", "tone", "structure", "minutes", "movements", "length_m", "paper_cm", "stats"]
    with open(out, "w") as f:
        f.write("\t".join(cols) + "\n")
        for j in jobs:
            st, err = results[j["svg"]]
            r = rows.get(j["svg"], {})
            vals = [j["label"], j["pid"], f"{j['K']:.3f}", j["source"], j["rule"]]
            for c in ["accuracy", "precision", "recall", "tone", "structure", "minutes", "movements", "length_m", "paper_cm"]:
                v = r.get(c, "nan")
                vals.append(f"{float(v):.4f}" if c != "movements" else str(v))
            stj = dict(st) if st else {"error": (err or "").strip().split("\n")[-1]}
            if "params" in stj and not isinstance(stj["params"], dict):
                stj["params"] = str(stj["params"])
            vals.append(json.dumps(stj, sort_keys=True, default=str))
            f.write("\t".join(vals) + "\n")
    summarize(out)


def summarize(path):
    import csv
    rows = list(csv.DictReader(open(path), delimiter="\t"))
    labs = []
    for r in rows:
        if r["label"] not in labs:
            labs.append(r["label"])
    print(f"{'config':34s} {'n':>3s} {'acc':>6s} {'min':>6s} {'prec':>6s} {'rec':>6s} {'tone':>6s} {'str':>6s} {'paper':>7s} {'minutes':>7s}")
    for lab in labs:
        rs = [r for r in rows if r["label"] == lab and not math.isnan(float(r["accuracy"]))]
        if not rs:
            print(f"{lab:34s} none")
            continue
        a = [float(r["accuracy"]) for r in rs]
        m = lambda c: np.mean([float(r[c]) for r in rs])
        pap = [float(r["paper_cm"]) for r in rs if not math.isnan(float(r["paper_cm"]))]
        print(f"{lab:34s} {len(rs):3d} {np.mean(a):6.2f} {np.min(a):6.1f} {m('precision'):6.3f} {m('recall'):6.3f} {m('tone'):6.3f} {m('structure'):6.3f} "
              f"{np.mean(pap) if pap else float('nan'):7.1f} {m('minutes'):7.1f}")


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--summary":
        summarize(sys.argv[2])
    else:
        main()
