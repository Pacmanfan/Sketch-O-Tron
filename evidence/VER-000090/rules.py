"""REQ-CHAT-20261205-017 design stage: fixed defaults and cheap automatic rules in
place of the PC's per-picture search (PROTOTYPE). Every rule looks only at the
working picture (what the device has), never at the original or a score.

A rule's thresholds were set by looking at these same 24 pictures, so its result
here is optimistic for unseen pictures; the report says so.
"""
import math

import numpy as np

import vectorize as V

START = V.START
# the median of the per-picture choices in measures.tsv (one fixed default per method)
MEDIAN = {
    "ink": {"method": "ink", "threshold": 0.5, "thick": 3.0, "spacing": 2.0, "angle": 45, "cross": 0.0, "eps": 0.3, "spur": 6, "speck": 0.6},
    "tone": {"method": "tone", "sigma": 1.2, "edge": 0.5, "levels": [0.35, 0.6], "spacing": 3.4, "angle": 45, "eps": 0.3, "spur": 6, "tone_blur": 1.5},
}


def otsu(gray):
    """Otsu's threshold of a 0..1 picture (256 bins): the device computes it from a
    256-entry histogram gathered while the rows stream past."""
    h, _ = np.histogram(np.clip(gray, 0, 1), bins=256, range=(0, 1))
    h = h.astype(np.float64)
    p = h / max(h.sum(), 1)
    omega = np.cumsum(p)
    mu = np.cumsum(p * np.arange(256))
    mu_t = mu[-1]
    with np.errstate(divide="ignore", invalid="ignore"):
        sb = (mu_t * omega - mu) ** 2 / (omega * (1 - omega))
    sb = np.nan_to_num(sb)
    k = int(np.argmax(sb))
    var_t = float(np.sum(p * (np.arange(256) - mu_t) ** 2))
    eta = float(sb[k] / var_t) if var_t > 0 else 0.0
    return (k + 0.5) / 256.0, eta


def features(gray, K):
    t, eta = otsu(gray)
    ink = gray < t
    mid = float(np.mean((gray > 0.2) & (gray < 0.8)))
    dark = float(np.mean(ink))
    # horizontal and vertical ink run lengths (units), streamed per row / per column
    runs = []
    for arr in (ink, ink.T):
        a = np.pad(arr.astype(np.int8), ((0, 0), (1, 1)))
        d = np.diff(a, axis=1)
        st = np.nonzero(d == 1)
        en = np.nonzero(d == -1)
        runs.append((en[1] - st[1]))
    hr, vr = runs
    # a stroke's width: the shorter of the horizontal and vertical run through a
    # pixel is approximated by the smaller of the two run-length medians
    med_h = float(np.median(hr)) / K if len(hr) else 0.0
    med_v = float(np.median(vr)) / K if len(vr) else 0.0
    p90 = float(np.percentile(np.concatenate([hr, vr]), 90)) / K if len(hr) + len(vr) else 0.0
    return {"otsu": t, "eta": eta, "mid": mid, "dark": dark, "run_med": min(med_h, med_v), "run_p90": p90}


def choose_method(f):
    # Shaded pictures have many mid greys and a weak two-level split.
    return "tone" if (f["mid"] > 0.25 or f["eta"] < 0.6) else "ink"


def auto(gray, K, base="median"):
    f = features(gray, K)
    m = choose_method(f)
    p = dict((MEDIAN if base == "median" else START)[m])
    if m == "ink":
        p["threshold"] = float(min(0.65, max(0.4, round(f["otsu"] * 20) / 20)))
        # broad ink is what is clearly wider than the usual line
        p["thick"] = float(min(7.0, max(2.0, round(2.0 * f["run_med"]))))
    p["_features"] = {k: round(v, 3) for k, v in f.items()}
    return p


RULES = ["start_oracle", "median_oracle", "start_ink", "median_ink", "median_tone", "otsu_thick_ink", "otsu_ink", "auto", "auto_method_only"]


TONE_VARIANTS = {
    "toneA": {},                                                   # MEDIAN tone
    "toneB": {"sigma": 0.8, "spacing": 2.5},                       # START tone
    "toneC": {"spacing": 2.5},
    "toneD": {"levels": [0.25, 0.45, 0.65]},
    "toneE": {"levels": [0.25, 0.45, 0.65], "spacing": 2.6},
    "toneF": {"sigma": 0.8},
    "toneG": {"spacing": 3.4, "levels": [0.3, 0.55, 0.8]},
    "toneH": {"sigma": 1.8},
    "toneI3": {"island": 3.0},
    "toneI4": {"island": 4.0},
    "toneI6": {"island": 6.0},
}


def make_rule(rule, chosen):
    m = chosen["method"]
    if rule in TONE_VARIANTS:
        def f(g, K, v=TONE_VARIANTS[rule]):
            p = dict(MEDIAN["tone"])
            p.update(v)
            return p
        return f
    if rule == "start_oracle":
        return lambda g, K: dict(START[m])
    if rule == "median_oracle":
        return lambda g, K: dict(MEDIAN[m])
    if rule == "start_ink":
        return lambda g, K: dict(START["ink"])
    if rule == "median_ink":
        return lambda g, K: dict(MEDIAN["ink"])
    if rule == "median_tone":
        return lambda g, K: dict(MEDIAN["tone"])
    if rule == "otsu_thick_ink":
        def f(g, K):
            p = auto(g, K, "median")
            if p["method"] != "ink":
                q = dict(MEDIAN["ink"])
                ff = features(g, K)
                q["threshold"] = float(min(0.65, max(0.4, round(ff["otsu"] * 20) / 20)))
                q["thick"] = float(min(7.0, max(2.0, round(2.0 * ff["run_med"]))))
                return q
            return p
        return f
    if rule == "otsu_ink":
        def f(g, K):
            q = dict(MEDIAN["ink"])
            ff = features(g, K)
            q["threshold"] = float(min(0.65, max(0.4, round(ff["otsu"] * 20) / 20)))
            return q
        return f
    if rule == "auto":
        return lambda g, K: auto(g, K, "median")
    if rule == "auto_start":
        return lambda g, K: auto(g, K, "start")
    if rule == "auto_method_only":
        def f(g, K):
            mm = choose_method(features(g, K))
            return dict(MEDIAN[mm])
        return f
    raise ValueError(rule)
