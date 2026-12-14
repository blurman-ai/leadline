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

fig, axes = plt.subplots(2, 3, figsize=(16.5, 10.5), dpi=150)
fig.patch.set_facecolor("#f7f9fb")

configs = [
    (20, "10 m", "30 m", [
        ("20 m: base (no #197)\nd1=21.71  p95=129.0", "data-local/inverse/shallow197/gr4_h20_base.plot", "#868e96"),
        ("20 m: #197 biharmonic (cap)\nd1=21.38  p95=123.8", "data-local/inverse/shallow197/gr4_h20_cap.plot", "#1c7ed6"),
        ("20 m: #197 pure AMLE (∞-Lap)\nd1=21.61  p95=122.7", "data-local/inverse/shallow197/gr4_h20_amle_pure.plot", "#2b8a3e"),
    ]),
    (10, "5 m", "20 m", [
        ("10 m: base (no #197)\nd1=39.46  p95=575.2", "data-local/inverse/shallow197/gr4_h10_base.plot", "#868e96"),
        ("10 m: #197 biharmonic (cap)\nd1=39.64  p95=556.6", "data-local/inverse/shallow197/gr4_h10_cap.plot", "#1c7ed6"),
        ("10 m: #197 pure AMLE (∞-Lap)\nd1=35.04  p95=542.7", "data-local/inverse/shallow197/gr4_h10_amle_pure.plot", "#2b8a3e"),
    ]),
]

for row_i, (L, l1_lbl, l2_lbl, panels) in enumerate(configs):
    ref_file = panels[0][1]
    l1, l2, ref, snd = read_segs(ref_file, "L1"), read_segs(ref_file, "L2"), read_segs(ref_file, "REF"), read_snd(ref_file)
    # bounding box from META
    meta = dict(tok.split("=") for tok in open(ref_file).readline().split()[1:] if "=" in tok)
    x0, y0, x1, y1 = float(meta["x0"])/1000, float(meta["y0"])/1000, float(meta["x1"])/1000, float(meta["y1"])/1000
    for col_i, (title, pfile, col) in enumerate(panels):
        ax = axes[row_i][col_i]
        ax.set_facecolor("#f0f4f8")
        ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.2, label=l1_lbl))
        ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.2, linestyles="--", label=l2_lbl))
        ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.0, label=f"Hidden {L} m"))
        ax.add_collection(LineCollection(read_segs(pfile, "RECON"), colors=col, linewidths=1.8, label="RECON"))
        for sx, sy, sz in snd:
            ax.scatter([sx], [sy], c="#102a43", s=12, zorder=6)
            ax.annotate(f"{sz:.0f}", (sx, sy), xytext=(2, 2), textcoords="offset points", fontsize=6.8, color="#102a43")
        ax.set_title(title, fontweight="bold", fontsize=10)
        ax.set_xlim(x0, x1); ax.set_ylim(y0, y1)
        ax.set_aspect("equal"); ax.grid(alpha=0.25)
        if col_i == 0:
            ax.set_ylabel("North (km)")
        if row_i == 1:
            ax.set_xlabel("East (km)")
        if col_i == 2:
            ax.legend(loc="lower right", fontsize=7.8, framealpha=0.92)

plt.tight_layout()
plt.savefig("gates/195_amle_vs_biharmonic.png", dpi=150)
print("saved gates/195_amle_vs_biharmonic.png")
