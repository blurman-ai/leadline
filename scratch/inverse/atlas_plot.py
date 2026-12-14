#!/usr/bin/env python3
import csv
import math
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
import numpy as np

def read_segs(path, tag):
    segs = []
    with open(path) as f:
        for line in f:
            p = line.split()
            if len(p) >= 6 and p[0] == "PLAN" and p[1] == tag:
                segs.append([(float(p[2])/1000, float(p[3])/1000),
                             (float(p[4])/1000, float(p[5])/1000)])
    return segs

def read_snd(path):
    pts = []
    with open(path) as f:
        for line in f:
            p = line.split()
            if len(p) >= 5 and p[0] == "PLAN" and p[1] == "SND":
                pts.append((float(p[2])/1000, float(p[3])/1000, float(p[4])))
    return pts

base = "data-local/inverse/base.plot"
l1 = read_segs(base, "L1")
l2 = read_segs(base, "L2")
ref = read_segs(base, "REF")
snd = read_snd(base)

rows = []
with open("data-local/inverse/atlas_windows.tsv") as f:
    for r in csv.DictReader(f, delimiter="\t"):
        rows.append(r)

fig, axes = plt.subplots(1, 3, figsize=(18, 6.2), dpi=160)
fig.patch.set_facecolor("#f7f9fb")

# Panel 1: Best-of-49 reachability map over the 8 km crop
ax = axes[0]
ax.set_facecolor("#f0f4f8")
ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.0, label="50 m (L1)"))
ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.2, linestyles="--", label="200 m (L2)"))
ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=0.7, alpha=0.35))
xs = [float(r["cx"])/1000 for r in rows]
ys = [float(r["cy"])/1000 for r in rows]
best = [float(r["best_p95"]) for r in rows]
sc = ax.scatter(xs, ys, c=best, cmap="RdYlGn_r", vmin=20, vmax=250, s=55, edgecolor="#102a43", linewidth=0.5, zorder=5)
cbar = plt.colorbar(sc, ax=ax, fraction=0.046, pad=0.03)
cbar.set_label("Best-of-49 p95 (m)")
for r in rows:
    wid = int(r["win_id"])
    if wid in (24, 50, 51, 52, 53, 19, 44):
        ax.annotate(f"w{wid}", (float(r["cx"])/1000, float(r["cy"])/1000),
                    textcoords="offset points", xytext=(5, 4), fontsize=7.5, fontweight="bold", color="#7f1d1d")
ax.set_title("Reachability: best-of-49 p95 (500 m windows)", fontweight="bold", fontsize=11)
ax.set_xlabel("East (km)"); ax.set_ylabel("North (km)")
ax.set_xlim(26.7, 34.9); ax.set_ylim(32.3, 40.4)
ax.set_aspect("equal")
ax.grid(alpha=0.25)

# Panel 2: Winning parameter family across the 8 km crop
ax = axes[1]
ax.set_facecolor("#f0f4f8")
ax.add_collection(LineCollection(l1, colors="#9fb3c8", linewidths=0.9))
ax.add_collection(LineCollection(l2, colors="#627d98", linewidths=1.0, linestyles="--"))
ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=0.7, alpha=0.35))

def fam(name):
    if name in ("shift05.plot", "power0.5.plot", "shift01.plot"):
        return ("power <= 0.5", "#d9480f")
    if name in ("fc0.25.plot", "fc1.plot"):
        return ("low fc-normal", "#1c7ed6")
    if name.startswith("b") or name in ("base.plot", "ts1.plot", "ts5.plot", "ts10.plot", "ts20.plot", "profile32.plot"):
        return ("profile ON", "#2b8a3e")
    return ("other (link/scale/test)", "#7950f2")

by_fam = {}
for r in rows:
    lbl, col = fam(r["best_plot"])
    by_fam.setdefault((lbl, col), ([], []))
    by_fam[(lbl, col)][0].append(float(r["cx"])/1000)
    by_fam[(lbl, col)][1].append(float(r["cy"])/1000)

for (lbl, col), (fx, fy) in by_fam.items():
    ax.scatter(fx, fy, c=col, s=55, edgecolor="#102a43", linewidth=0.5, label=f"{lbl} ({len(fx)})", zorder=5)
ax.set_title("Winning regime per 500 m window", fontweight="bold", fontsize=11)
ax.set_xlabel("East (km)")
ax.set_xlim(26.7, 34.9); ax.set_ylim(32.3, 40.4)
ax.set_aspect("equal")
ax.legend(loc="lower left", fontsize=8, framealpha=0.92)
ax.grid(alpha=0.25)

# Panel 3: Zoom on worst dead zone (windows 50-53)
ax = axes[2]
ax.set_facecolor("#f0f4f8")
ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.5, label="50 m (L1)"))
ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.5, linestyles="--", label="200 m (L2)"))
ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.0, label="Hidden 100 m (REF)"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/base.plot", "RECON"),
                                 colors="#adb5bd", linewidths=1.3, label="base RECON"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/fc8.plot", "RECON"),
                                 colors="#d9480f", linewidths=1.6, label="fc8 RECON"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/test32.plot", "RECON"),
                                 colors="#1c7ed6", linewidths=1.6, label="test32 RECON"))
for sx, sy, sz in snd:
    if 30.5 <= sx <= 33.2 and 37.6 <= sy <= 39.8:
        ax.scatter([sx], [sy], c="#102a43", s=16, zorder=6)
        ax.annotate(f"{sz:.0f}", (sx, sy), xytext=(3, 2), textcoords="offset points", fontsize=7.5, color="#102a43")
ax.set_title("Worst dead zone: windows 50-53 (p95 = 209-302 m)", fontweight="bold", fontsize=11)
ax.set_xlabel("East (km)")
ax.set_xlim(30.6, 33.1); ax.set_ylim(37.7, 39.7)
ax.set_aspect("equal")
ax.legend(loc="lower right", fontsize=7.8, framealpha=0.92)
ax.grid(alpha=0.25)

plt.tight_layout()
plt.savefig("gates/195_inverse_atlas.png", dpi=160)
print("saved gates/195_inverse_atlas.png")
