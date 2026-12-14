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

fig, axes = plt.subplots(2, 2, figsize=(13.5, 11.2), dpi=155)
fig.patch.set_facecolor("#f7f9fb")

rows = [
    (20, "10 m", "30 m",
     "20 m BEFORE: base [FAIL]\nmaxT10=98.3°  spk=5  wigR=2.54  d1=21.71",
     "data-local/inverse/shallow197/gr4_h20_base.plot",
     "20 m AFTER: h10_w_a3 (#197+warp+ts6+aniso3) [PASS]\nmaxT10=57.6°  spk=1  wigR=1.37  d1=21.31  p95=124.1",
     "data-local/inverse/shallow197/gr4_h20_h10_w_a3.plot"),
    (10, "5 m", "20 m",
     "10 m BEFORE: base [FAIL]\nmaxT10=132.3°  spk=7  wigR=1.85  stick=117°",
     "data-local/inverse/shallow197/gr4_h10_base.plot",
     "10 m AFTER: h10_w_a3 (#197+warp+ts6+aniso3) [PASS]\nmaxT10=48.9°  spk=0  wigR=1.13  stick=10.4°  p95=556.0",
     "data-local/inverse/shallow197/gr4_h10_h10_w_a3.plot"),
]

for r_i, (L, l1_lbl, l2_lbl, t0, f0, t1, f1) in enumerate(rows):
    l1, l2, ref, snd = read_segs(f0, "L1"), read_segs(f0, "L2"), read_segs(f0, "REF"), read_snd(f0)
    meta = dict(tok.split("=") for tok in open(f0).readline().split()[1:] if "=" in tok)
    x0, y0, x1, y1 = float(meta["x0"])/1000, float(meta["y0"])/1000, float(meta["x1"])/1000, float(meta["y1"])/1000
    for c_i, (title, pfile, col) in enumerate([(t0, f0, "#d9480f"), (t1, f1, "#2b8a3e")]):
        ax = axes[r_i][c_i]
        ax.set_facecolor("#f0f4f8")
        ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.2, label=l1_lbl))
        ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.2, linestyles="--", label=l2_lbl))
        ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.1, label=f"Hidden {L} m"))
        ax.add_collection(LineCollection(read_segs(pfile, "RECON"), colors=col, linewidths=1.9, label="RECON"))
        for sx, sy, sz in snd:
            ax.scatter([sx], [sy], c="#102a43", s=13, zorder=6)
            ax.annotate(f"{sz:.1f}", (sx, sy), xytext=(2, 2), textcoords="offset points", fontsize=6.6, color="#102a43")
        ax.set_title(title, fontweight="bold", fontsize=9.8)
        ax.set_xlim(x0, x1); ax.set_ylim(y0, y1)
        ax.set_aspect("equal"); ax.grid(alpha=0.25)
        if c_i == 0:
            ax.set_ylabel("North (km)")
        if r_i == 1:
            ax.set_xlabel("East (km)")
        if c_i == 1:
            ax.legend(loc="lower right", fontsize=8.0, framealpha=0.92)

plt.tight_layout()
plt.savefig("gates/195_h10_smooth_gate.png", dpi=155)
print("saved gates/195_h10_smooth_gate.png")
