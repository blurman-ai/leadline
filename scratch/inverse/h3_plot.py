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

base = "data-local/inverse/base.plot"
l1 = read_segs(base, "L1")
l2 = read_segs(base, "L2")
ref = read_segs(base, "REF")
snd = read_snd(base)

fig, axes = plt.subplots(1, 3, figsize=(17, 5.8), dpi=160)
fig.patch.set_facecolor("#f7f9fb")

panels = [
    ("Before H3: link4 (navier hinge ON)\nwin 50-52 p95 = 283-332 m", "data-local/inverse/link4.plot", "#d9480f"),
    ("H3: nohinge (--no-tension-navier-contours)\nwin 50-52 p95 = 36-78 m", "data-local/inverse/nohinge.plot", "#2b8a3e"),
    ("H3: kink (--tension-contour-kink-hinges)\nvs nohinge_p3 (blue)", "data-local/inverse/kink.plot", "#1c7ed6"),
]

for idx, (title, pfile, col) in enumerate(panels):
    ax = axes[idx]
    ax.set_facecolor("#f0f4f8")
    ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.5, label="50 m (L1)"))
    ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.4, linestyles="--", label="200 m (L2)"))
    ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.2, label="Hidden 100 m (REF)"))
    ax.add_collection(LineCollection(read_segs(pfile, "RECON"), colors=col, linewidths=1.9, label="RECON"))
    if idx == 2:
        ax.add_collection(LineCollection(read_segs("data-local/inverse/nohinge_p3.plot", "RECON"),
                                         colors="#7950f2", linewidths=1.6, linestyles="-.", label="nohinge_p3"))
    for sx, sy, sz in snd:
        if 30.5 <= sx <= 33.2 and 37.6 <= sy <= 39.8:
            ax.scatter([sx], [sy], c="#102a43", s=16, zorder=6)
            ax.annotate(f"{sz:.0f}", (sx, sy), xytext=(3, 2), textcoords="offset points", fontsize=7.5, color="#102a43")
    ax.set_title(title, fontweight="bold", fontsize=10.5)
    ax.set_xlabel("East (km)")
    if idx == 0:
        ax.set_ylabel("North (km)")
    ax.set_xlim(30.6, 33.1); ax.set_ylim(37.7, 39.7)
    ax.set_aspect("equal")
    ax.legend(loc="lower right", fontsize=8, framealpha=0.92)
    ax.grid(alpha=0.25)

plt.tight_layout()
plt.savefig("gates/195_inverse_h3.png", dpi=160)
print("saved gates/195_inverse_h3.png")
