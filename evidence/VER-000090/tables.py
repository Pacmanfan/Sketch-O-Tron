#!/usr/bin/env python3
"""REQ-CHAT-20261205-017 design stage: markdown tables from the prototype results
(tmp/req017/results/*.tsv). PROTOTYPE ESTIMATES."""
import csv, math, os, sys
import numpy as np
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "results")

def rows(exp):
    return list(csv.DictReader(open(os.path.join(R, exp + ".tsv")), delimiter="\t"))

def stat(rs, lab):
    x = [r for r in rs if r["label"] == lab and not math.isnan(float(r["accuracy"]))]
    m = lambda c: np.mean([float(r[c]) for r in x])
    a = [float(r["accuracy"]) for r in x]
    return {"n": len(x), "acc": np.mean(a), "min": min(a), "prec": m("precision"), "rec": m("recall"), "tone": m("tone"), "str": m("structure"),
            "paper": m("paper_cm"), "minutes": m("minutes"), "pmin": min(float(r["precision"]) for r in x), "rmin": min(float(r["recall"]) for r in x)}

def table(exp, labs, names=None):
    rs = rows(exp)
    if names is None and any("=" in l for l in labs):
        names = [l.split("=", 1)[1] if "=" in l else l for l in labs]
        labs = [l.split("=", 1)[0] for l in labs]
    print("| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|")
    for i, lab in enumerate(labs):
        s = stat(rs, lab)
        nm = names[i] if names else lab
        print(f"| {nm} | {s['acc']:.2f} | {s['min']:.1f} | {s['prec']:.3f} | {s['rec']:.3f} | {s['tone']:.3f} | {s['str']:.3f} | {s['paper']:.1f} | {s['minutes']:.1f} |")
    print()

if __name__ == "__main__":
    for spec in sys.argv[1:]:
        exp, labs = spec.split(":", 1)
        table(exp, labs.split(";"))
