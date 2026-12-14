#!/usr/bin/env python3
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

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

fig, axes = plt.subplots(1, 2, figsize=(13.5, 6.2), dpi=155)
fig.patch.set_facecolor("#f7f9fb")

crops = [
    ("Bank 1: 10.3 m (GR4 20 m holdout)", (33.38, 33.70), (49.78, 50.10)),
    ("Bank 2: 19.0 m (GR4 20 m holdout)", (33.62, 33.92), (49.28, 49.56)),
]

f0  = "data-local/inverse/shallow197/gr4_h20_ct0.plot"
f4  = "data-local/inverse/shallow197/gr4_h20_ct4.plot"
f16 = "data-local/inverse/shallow197/gr4_h20_ct16.plot"
f64 = "data-local/inverse/shallow197/gr4_h20_ct64.plot"

for idx, (title, xlim, ylim) in enumerate(crops):
    ax = axes[idx]
    ax.set_facecolor("#f0f4f8")
    ax.add_collection(LineCollection(read_segs(f0, "L1"), colors="#7a8b99", linewidths=1.3, label="10 m"))
    ax.add_collection(LineCollection(read_segs(f0, "L2"), colors="#455a64", linewidths=1.3, linestyles="--", label="30 m"))
    ax.add_collection(LineCollection(read_segs(f0, "REF"), colors="#102a43", linewidths=2.5, label="Hidden 20 m"))
    ax.add_collection(LineCollection(read_segs(f0,  "RECON"), colors="#adb5bd", linewidths=1.8, label="ct=0 (no crest)"))
    ax.add_collection(LineCollection(read_segs(f4,  "RECON"), colors="#1c7ed6", linewidths=1.8, label="ct=4"))
    ax.add_collection(LineCollection(read_segs(f16, "RECON"), colors="#2b8a3e", linewidths=1.9, label="ct=16"))
    ax.add_collection(LineCollection(read_segs(f64, "RECON"), colors="#d9480f", linewidths=1.7, linestyles="--", label="ct=64"))
    for sx, sy, sz in read_snd(f0):
        if xlim[0]-0.05 <= sx <= xlim[1]+0.05 and ylim[0]-0.05 <= sy <= ylim[1]+0.05:
            ax.scatter([sx], [sy], c="#102a43", s=24, zorder=6)
            ax.annotate(f"{sz:.1f}", (sx, sy), xytext=(4, 3), textcoords="offset points", fontsize=9, fontweight="bold", color="#102a43")
    ax.set_title(title, fontweight="bold", fontsize=11)
    ax.set_xlim(*xlim); ax.set_ylim(*ylim)
    ax.set_aspect("equal"); ax.grid(alpha=0.25)
    ax.set_xlabel("East (km)")
    if idx == 0:
        ax.set_ylabel("North (km)")
    ax.legend(loc="lower right", fontsize=8.2, framealpha=0.92)

plt.tight_layout()
plt.savefig("gates/195_h11_crest_zoom.png", dpi=155)
print("saved gates/195_h11_crest_zoom.png")
