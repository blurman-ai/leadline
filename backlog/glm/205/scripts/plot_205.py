#!/usr/bin/env python3
"""#205 figure: where a longer tension length acts, and what the chart-level controls do.

Panel A: whole-chart direction-1 mean deviation vs tensionScale, per tune chart (frozen sample).
Panel B: mean |Delta dev| per LOCAL bracket-strip-width bin, base vs ts10 — the local scale, not the
         chart average.
Panel C: the two frozen #201 sites at one tensionScale grid (unexcused breaks > 50 deg at 10 m).
Inputs: backlog/glm/205/tables/tune.tsv, data-local/205/{base,ts*,s_gr4_*,s10_jp44_*}. Read-only.
"""
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = os.getcwd()
OUT = os.path.join(ROOT, "gates/205")
os.makedirs(OUT, exist_ok=True)
TAGS = ["ts1", "base", "ts5", "ts10"]
TS = {"ts1": 1.0, "base": 2.5, "ts5": 5.0, "ts10": 10.0}
CHARTS = [("GR4APP12", "GR4APP12__GR5V6K02"), ("JP34NC8G", "JP34NC8G__JP54NC8H"),
          ("US3EC08M", "US3EC08M__US5BALAD"), ("AU439145", "AU439145__AU5CPT01"),
          ("GR3CFQQK", "GR3CFQQK__GR5QQK01")]


def read_d1(pair, tag):
    path = os.path.join(ROOT, "data-local/205", tag, f"{tag}__{pair}.rec.tsv")
    vals = []
    with open(path) as fh:
        head = fh.readline().rstrip("\n").split("\t")
        idx = {k: i for i, k in enumerate(head)}
        for line in fh:
            p = line.rstrip("\n").split("\t")
            if len(p) < len(head) or int(float(p[idx["dir"]])) != 1:
                continue
            vals.append((abs(float(p[idx["dev"]])), float(p[idx["width"]])))
    return vals


fig = plt.figure(figsize=(13.5, 4.4))
axa, axb, axc = fig.add_subplot(1, 3, 1), fig.add_subplot(1, 3, 2), fig.add_subplot(1, 3, 3)

# --- Panel A: whole-chart mean deviation vs tensionScale
for chart, pair in CHARTS:
    base = None
    ys = []
    for tag in TAGS:
        v = read_d1(pair, tag)
        mean = sum(x[0] for x in v) / len(v)
        base = base or mean
        ys.append(100.0 * mean / base)
    axa.plot([TS[t] for t in TAGS], ys, marker="o", label=chart)
axa.axhline(100.0, color="0.6", lw=0.8)
axa.set_xscale("log")
axa.set_xlabel("tensionScale (L_t = ts x mesh median edge)")
axa.set_ylabel("whole-chart dir-1 mean dev, % of the ts=2.5 value")
axa.set_title("A. Longer tension: mean position")
axa.legend(fontsize=7, loc="lower left")
axa.grid(alpha=0.3)

# --- Panel B: local strip-width bins, base vs ts10
bins = [(0, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 5000), (5000, 1e9)]
for chart, pair in CHARTS:
    a, b = read_d1(pair, "base"), read_d1(pair, "ts10")
    if len(a) != len(b):
        raise SystemExit(f"population mismatch {pair}")
    xs, ys = [], []
    for lo, hi in bins:
        sel = [i for i in range(len(a)) if lo <= a[i][1] < hi]
        if not sel:
            continue
        xs.append(0.5 * (lo + min(hi, 10000)))
        ys.append(sum(abs(b[i][0] - a[i][0]) for i in sel) / len(sel))
    axb.plot(xs, ys, marker="o", label=chart)
axb.set_xscale("log")
axb.set_xlabel("local bracket-strip width at the sample (m)")
axb.set_ylabel("mean |dev(ts10) - dev(ts2.5)| (m)")
axb.set_title("B. The lever acts where the local strip is wide")
axb.legend(fontsize=7)
axb.grid(alpha=0.3)

# --- Panel C: the two frozen #201 sites, smoothness at the same ts grid
def site_curve(tsv, tags, label, marker):
    rows = {}
    with open(os.path.join(ROOT, tsv)) as fh:
        head = fh.readline().rstrip("\n").split("\t")
        for line in fh:
            p = line.rstrip("\n").split("\t")
            if len(p) == len(head):
                rows[p[0]] = dict(zip(head, p))
    xs, ys = [], []
    for tag, ts in tags:
        if tag not in rows:
            continue
        xs.append(ts)
        ys.append(float(rows[tag]["maxUnexc10"]))
    axc.plot(xs, ys, marker=marker, label=label)


site_curve("backlog/glm/205/tables/sites.tsv",
           [("s_gr4_ts1", 1.0), ("s_gr4_base", 2.5), ("s_gr4_ts5", 5.0), ("s_gr4_ts10", 10.0)],
           "GR4APP12 100 m bend site", "s")
site_curve("backlog/glm/205/tables/jp44_10m.tsv",
           [("s10_jp44_ts25", 2.5), ("s10_jp44_ts5", 5.0), ("s10_jp44_ts10", 10.0)],
           "JP44MONC 10 m shelf site", "o")
axc.axhline(50.0, color="0.6", lw=0.8, ls="--")
axc.text(2.6, 53.0, "spike threshold 50 deg", fontsize=7, color="0.4")
axc.set_xlabel("tensionScale")
axc.set_ylabel("worst UNEXCUSED break at the site (deg)")
axc.set_title("C. #201 sites: a narrow window vs no window")
axc.legend(fontsize=7)
axc.grid(alpha=0.3)

fig.tight_layout()
path = os.path.join(OUT, "205_sensitivity_and_local_scale.png")
fig.savefig(path, dpi=130)
print(path)
