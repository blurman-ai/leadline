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

fig, axes = plt.subplots(1, 3, figsize=(16.5, 5.6), dpi=155)
fig.patch.set_facecolor("#f7f9fb")

crops = [
    ("Defect 1: 10.3 m shoal (20 m holdout)", 20, (33.36, 33.72), (49.76, 50.12)),
    ("Defect 2: 19.0 m bank (20 m holdout)", 20, (33.62, 33.94), (49.26, 49.56)),
    ("Defect 3: 13.3 / 15.2 / 6.3 channel (10 m holdout)", 10, (33.48, 34.15), (50.00, 50.72)),
]

for idx, (title, L, xlim, ylim) in enumerate(crops):
    ax = axes[idx]
    ax.set_facecolor("#f0f4f8")
    f_base = f"data-local/inverse/shallow197/gr4_h{L}_h10_w_a3.plot"
    f_tps  = f"data-local/inverse/shallow197/gr4_h{L}_tps50.plot"
    f_fc0  = f"data-local/inverse/shallow197/gr4_h{L}_tps50_fc0.plot"
    ax.add_collection(LineCollection(read_segs(f_base, "L1"), colors="#7a8b99", linewidths=1.3, label="L1"))
    ax.add_collection(LineCollection(read_segs(f_base, "L2"), colors="#455a64", linewidths=1.3, linestyles="--", label="L2"))
    ax.add_collection(LineCollection(read_segs(f_base, "REF"), colors="#102a43", linewidths=2.4, label=f"Hidden {L} m"))
    ax.add_collection(LineCollection(read_segs(f_base, "RECON"), colors="#2b8a3e", linewidths=1.8, label="h10_w_a3 (ts6)"))
    ax.add_collection(LineCollection(read_segs(f_tps,  "RECON"), colors="#1c7ed6", linewidths=1.8, linestyles="-.", label="tps50 (fc=4)"))
    ax.add_collection(LineCollection(read_segs(f_fc0,  "RECON"), colors="#d9480f", linewidths=1.8, linestyles=":", label="tps50_fc0 (fc=0)"))
    for sx, sy, sz in read_snd(f_base):
        if xlim[0]-0.05 <= sx <= xlim[1]+0.05 and ylim[0]-0.05 <= sy <= ylim[1]+0.05:
            ax.scatter([sx], [sy], c="#102a43", s=22, zorder=6)
            ax.annotate(f"{sz:.1f}", (sx, sy), xytext=(4, 3), textcoords="offset points", fontsize=8.5, fontweight="bold", color="#102a43")
    ax.set_title(title, fontweight="bold", fontsize=10.5)
    ax.set_xlim(*xlim); ax.set_ylim(*ylim)
    ax.set_aspect("equal"); ax.grid(alpha=0.25)
    ax.set_xlabel("East (km)")
    if idx == 0:
        ax.set_ylabel("North (km)")
    ax.legend(loc="lower right", fontsize=7.8, framealpha=0.92)

plt.tight_layout()
plt.savefig("gates/195_three_defects_zoom.png", dpi=155)
print("saved gates/195_three_defects_zoom.png")
