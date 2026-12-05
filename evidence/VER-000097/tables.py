#!/usr/bin/env python3
"""REQ-CHAT-20261205-017 step 6: the tables of record from the C++ port.

Inputs (this directory): lines<set>.tsv from `sot-art-lab score-lines --jobs jobs<set>.tsv
--paths paths<set>`, paper<set>.tsv from `paper.py jobs<set>.tsv paths<set>`, time24.tsv /
time4.tsv from score-lines --threads 1, exact24.tsv from score-lines --exact-reference;
the design report's references in evidence/VER-000090/. 95 % confidence intervals: percentile
bootstrap over the pictures, 20000 resamples, seed 1.
"""
import csv, os, re, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
EV = os.path.join(ROOT, "evidence", "VER-000090")


def acc(p, r, tone, struct):
    f1 = 2 * p * r / (p + r) if p + r > 0 else 0.0
    return 100 * (0.6 * f1 + 0.2 * tone + 0.2 * struct)


def tsv(path):
    return list(csv.DictReader(open(path), delimiter="\t"))


def lines(tag, name="lines"):
    rows = tsv(os.path.join(HERE, f"{name}{tag}.tsv"))
    pap = {}
    pfile = os.path.join(HERE, f"paper{tag}.tsv")
    if os.path.exists(pfile):
        for l in open(pfile):
            n, v = l.rstrip("\n").split("\t")
            pid, t = n.rsplit(".tier", 1)
            pap[(pid, int(t))] = float(v)
    out = {}
    for r in rows:
        k = (r["name"], int(r["tier"]))
        r["paper"] = pap.get(k, float("nan"))
        out[k] = r
    return out


def boot(x, seed=1, n=20000):
    x = np.asarray(x, float)
    rng = np.random.default_rng(seed)
    idx = rng.integers(0, len(x), (n, len(x)))
    m = x[idx].mean(axis=1)
    return x.mean(), np.percentile(m, 2.5), np.percentile(m, 97.5)


# the PC drawings' accuracy of record (SOT-GAL-007; the report's 94.55)
pc = {r["id"]: float(r["accuracy"]) for r in tsv(os.path.join(ROOT, "examples", "gallery", "svg", "measures.tsv"))}
raster = {}
for r in tsv(os.path.join(EV, "reference_raster_looks.tsv")):
    if r["ok"] != "1":
        continue
    a = acc(float(r["precision"]), float(r["recall"]), float(r["tone"]), float(r["structure"]))
    if a > raster.get(r["id"], (-1, ""))[0]:
        raster[r["id"]] = (a, r["look"])
# the prototype, from the design report's tables (rounded as printed there)
proto_tier = {1: 92.85, 2: 92.47, 3: 92.18, 4: 91.68, 5: 89.11}
proto_pic = {}
doc = open(os.path.join(ROOT, "docs", "audits", "line-drawing-on-device.md")).read()
for m in re.finditer(r"^\| ([a-z-]+) \| [\d.]+ \| [\d.]+ \([a-z_]+\) \| ([\d.]+) \| [^|]+\| ([\d.]+) \| [\d.]+ \| ([\d.]+) \|", doc, re.M):
    proto_pic[m.group(1)] = (float(m.group(2)), float(m.group(3)), float(m.group(4)))


def main():
    L = lines("24")
    ids = sorted({k[0] for k in L})
    print(f"PC mean {np.mean([pc[i] for i in ids]):.2f}; raster best mean {np.mean([raster[i][0] for i in ids]):.2f}; {len(ids)} pictures\n")
    print("| Tier | K | Needs | Accuracy (95 % CI) | Prototype | Difference | Lowest | Against the PC (CI) | Against the best raster look (CI); better on |"
          " Lowest precision / recall | Paper crossed, cm: mean / max | Minutes: mean / max |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    needs = {1: 44, 2: 31, 3: 19, 4: 13, 5: 7}
    for t in range(1, 6):
        rs = [L[(i, t)] for i in ids]
        a = [float(r["accuracy"]) for r in rs]
        m, lo, hi = boot(a)
        dp = boot([float(r["accuracy"]) - pc[r["name"]] for r in rs])
        dr = boot([float(r["accuracy"]) - raster[r["name"]][0] for r in rs])
        better = sum(float(r["accuracy"]) > raster[r["name"]][0] for r in rs)
        print(f"| {t} | {float(rs[0]['K']):.2f} | {needs[t]} KB | **{m:.2f}** ({lo:.1f}–{hi:.1f}) | {proto_tier[t]:.2f} | {m - proto_tier[t]:+.2f} | {min(a):.1f} |"
              f" {dp[0]:+.2f} ({dp[1]:+.1f} to {dp[2]:+.1f}) | {dr[0]:+.1f} ({dr[1]:+.1f} to {dr[2]:+.1f}); {better} of {len(rs)} |"
              f" {min(float(r['precision']) for r in rs):.3f} / {min(float(r['recall']) for r in rs):.3f} |"
              f" {np.mean([r['paper'] for r in rs]):.1f} / {max(r['paper'] for r in rs):.1f} |"
              f" {np.mean([float(r['minutes']) for r in rs]):.1f} / {max(float(r['minutes']) for r in rs):.1f} |")
    E = lines("24", "exact") if os.path.exists(os.path.join(HERE, "exact24.tsv")) else None
    if E:
        print("\nWith the exactly placed tone and structure reference (--exact-reference):",
              ", ".join(f"Tier {t} {np.mean([float(E[(i, t)]['accuracy']) for i in ids]):.2f}" for t in range(1, 6)))
    print("\n| Picture | PC drawing | Best raster look | Tier 1 | Prototype Tier 1 | Tier 1 precision / recall | Tier 1 paper, cm | Tier 1 minutes | Tier 3 | Prototype Tier 3 | Tier 5 |")
    print("|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|")
    for i in ids:
        r1, r3, r5 = L[(i, 1)], L[(i, 3)], L[(i, 5)]
        p = proto_pic.get(i, (float("nan"),) * 3)
        print(f"| {i} | {pc[i]:.1f} | {raster[i][0]:.1f} ({raster[i][1]}) | {float(r1['accuracy']):.1f} | {p[0]:.1f} | {float(r1['precision']):.3f} / {float(r1['recall']):.3f} |"
              f" {r1['paper']:.1f} | {float(r1['minutes']):.1f} | {float(r3['accuracy']):.1f} | {p[2]:.1f} | {float(r5['accuracy']):.1f} |")
    for tag, title in (("15", "The other 15 gallery pictures (generated art, showcase, calibration), original = the bundle's analysis PNG"),
                       ("9", "The 9 image-regression pictures (tests/image_regression/images), stored as the device stores them"),
                       ("4", "The four bundled samples")):
        if not os.path.exists(os.path.join(HERE, f"lines{tag}.tsv")):
            continue
        S = lines(tag)
        sids = sorted({k[0] for k in S})
        print(f"\n{title}:\n")
        print("| Tier | Accuracy (mean) | Lowest | Lowest precision / recall | Paper crossed, cm: mean / max | Minutes: mean / max |")
        print("|---|---:|---:|---:|---:|---:|")
        for t in range(1, 6):
            rs = [S[(i, t)] for i in sids]
            a = [float(r["accuracy"]) for r in rs]
            lo = min(rs, key=lambda r: float(r["accuracy"]))
            print(f"| {t} | {np.mean(a):.2f} | {min(a):.1f} ({lo['name']}) | {min(float(r['precision']) for r in rs):.3f} / {min(float(r['recall']) for r in rs):.3f} |"
                  f" {np.mean([r['paper'] for r in rs]):.1f} / {max(r['paper'] for r in rs):.1f} |"
                  f" {np.mean([float(r['minutes']) for r in rs]):.1f} / {max(float(r['minutes']) for r in rs):.1f} |")
        print("\n| Picture | Tier 1 | precision / recall | paper, cm | minutes | Tier 3 | Tier 5 |")
        print("|---|---:|---:|---:|---:|---:|---:|")
        for i in sids:
            r1, r3, r5 = S[(i, 1)], S[(i, 3)], S[(i, 5)]
            print(f"| {i} | {float(r1['accuracy']):.1f} | {float(r1['precision']):.3f} / {float(r1['recall']):.3f} | {r1['paper']:.1f} | {float(r1['minutes']):.1f} |"
                  f" {float(r3['accuracy']):.1f} | {float(r5['accuracy']):.1f} |")
    for tag in ("24", "4"):
        f = os.path.join(HERE, f"time{tag}.tsv")
        if not os.path.exists(f):
            continue
        T = tsv(f)
        print(f"\nHost time per stage, ms, one thread ({'the 24 pictures' if tag == '24' else 'the four samples'}): mean / max\n")
        print("| Tier | Framing | Lines and tone (A-C) | Route | Planning | Total |")
        print("|---|---:|---:|---:|---:|---:|")
        for t in range(1, 6):
            rs = [r for r in T if int(r["tier"]) == t]
            c = lambda k: f"{np.mean([float(r[k]) for r in rs]):.1f} / {max(float(r[k]) for r in rs):.1f}"
            print(f"| {t} | {c('frame_ms')} | {c('lines_ms')} | {c('route_ms')} | {c('plan_ms')} | {c('total_ms')} |")


if __name__ == "__main__":
    main()
