#!/usr/bin/env python3
"""Plot the flat-floors scene probe rows (plotting only — geometry comes from the C++ probe).

Input: backlog/glm/flat_floors/runs/scene_probe2.out (SCENE ROW / CENSUS lines).
Output: backlog/glm/flat_floors/crops/scene_cuts.png (three transects) and
        backlog/glm/flat_floors/crops/scene_shelf_map.png (shelf sample map for each surface).
"""
import os
import re
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

OUT = os.path.join(os.path.dirname(__file__), "crops")
os.makedirs(OUT, exist_ok=True)

rows = []
for line in open(sys.argv[1] if len(sys.argv) > 1 else "backlog/glm/flat_floors/runs/scene_probe2.out"):
    if not line.startswith("SCENE ROW"):
        continue
    parts = line.split()
    d = {"cut": parts[2].split("=")[1], "x": float(parts[3].split("=")[1]), "truth": float(parts[4].split("=")[1])}
    for tok in parts[5:]:
        k, v = tok.split("=")
        d[k] = float(v)
    rows.append(d)

methods = [("naive", "#888888"), ("strip", "#2f9e44"), ("canonical", "#e8590c"), ("tension", "#7048e8")]
rungs = [5.0, 10.0, 15.0, 20.0]

fig, axes = plt.subplots(3, 1, figsize=(11, 10), sharex=False)
for ax, cut in zip(axes, ["y347", "y150", "y758"]):
    cr = sorted([r for r in rows if r["cut"] == cut], key=lambda r: r["x"])
    ax.plot([r["x"] for r in cr], [r["truth"] for r in cr], color="#1971c2", lw=2.2, label="truth")
    for m, c in methods:
        ax.plot([r["x"] for r in cr], [r[m] for r in cr], color=c, lw=1.2, label=m)
    for rg in rungs:
        ax.axhline(rg, color="#adb5bd", lw=0.5, ls=":")
    ax.set_title(f"cut {cut}")
    ax.set_ylabel("depth, m")
    ax.invert_yaxis()
    ax.legend(loc="lower left", fontsize=7, ncol=5)
fig.tight_layout()
fig.savefig(os.path.join(OUT, "scene_cuts.png"), dpi=110)
print("wrote", os.path.join(OUT, "scene_cuts.png"))

# Shelf map: samples within 0.15 m of a rung while truth deviates > 0.5 m, per method.
fig, axes = plt.subplots(1, 4, figsize=(16, 4.4), sharex=True, sharey=True)
for ax, (m, c) in zip(axes, methods):
    xs, ys, cs = [], [], []
    cut_y = {"y347": 347.0, "y150": 150.0, "y758": 758.0}
    for r in rows:
        z = r[m]
        for rg in rungs:
            if abs(z - rg) <= 0.15 and abs(r["truth"] - rg) > 0.5:
                xs.append(r["x"])
                ys.append(cut_y[r["cut"]])
                cs.append(abs(r["truth"] - rg))
                break
    sc = ax.scatter(xs, ys, c=cs, s=6, cmap="YlOrRd", vmin=0.5, vmax=5.5)
    ax.set_title(f"{m}: {len(xs)} shelf samples")
    ax.set_xlim(0, 1000)
    ax.set_ylim(0, 1000)
    ax.set_aspect("equal")
fig.colorbar(sc, ax=axes, shrink=0.8, label="|truth − rung|, m")
fig.savefig(os.path.join(OUT, "scene_shelf_map.png"), dpi=110)
print("wrote", os.path.join(OUT, "scene_shelf_map.png"))
