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

base_p = "data-local/inverse/t197/gr4_h20_base.plot"
cap_p = "data-local/inverse/t197/gr4_h20_cap50_r5.plot"
l1, l2, ref, snd = read_segs(base_p, "L1"), read_segs(base_p, "L2"), read_segs(base_p, "REF"), read_snd(base_p)

fig, axes = plt.subplots(1, 2, figsize=(13.5, 6.2), dpi=160)
fig.patch.set_facecolor("#f7f9fb")

panels = [
    ("Before #197: base (4096 nodes)\nOnly 9 nodes in 10-30 m (0.2%); p95 = 129.0 m", base_p, "#d9480f"),
    ("After #197: --sched-max-depth 50 --sched-max-density-ratio 5\n2,061 nodes in 10-30 m (229x); p95 = 123.8 m", cap_p, "#2b8a3e"),
]

for idx, (title, pfile, col) in enumerate(panels):
    ax = axes[idx]
    ax.set_facecolor("#f0f4f8")
    ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.3, label="10 m (L1)"))
    ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.3, linestyles="--", label="30 m (L2)"))
    ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.2, label="Hidden 20 m (REF)"))
    ax.add_collection(LineCollection(read_segs(pfile, "RECON"), colors=col, linewidths=1.8, label="RECON 20 m"))
    for sx, sy, sz in snd:
        ax.scatter([sx], [sy], c="#102a43", s=16, zorder=6)
        ax.annotate(f"{sz:.0f}", (sx, sy), xytext=(3, 2), textcoords="offset points", fontsize=7.5, color="#102a43")
    ax.set_title(title, fontweight="bold", fontsize=10)
    ax.set_xlabel("East (km)")
    if idx == 0:
        ax.set_ylabel("North (km)")
    ax.set_xlim(33.2, 34.8); ax.set_ylim(49.2, 50.8)
    ax.set_aspect("equal"); ax.legend(loc="lower right", fontsize=8.2, framealpha=0.92); ax.grid(alpha=0.25)

plt.tight_layout()
plt.savefig("gates/197_shallow_cap_20m.png", dpi=160)
print("saved gates/197_shallow_cap_20m.png")
