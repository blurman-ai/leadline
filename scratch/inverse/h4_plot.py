#!/usr/bin/env python3
import csv, math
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

rows = list(csv.DictReader(open("data-local/inverse/h4_windows.tsv"), delimiter="\t"))
base = "data-local/inverse/base.plot"
l1, l2, ref, snd = read_segs(base, "L1"), read_segs(base, "L2"), read_segs(base, "REF"), read_snd(base)

fig, axes = plt.subplots(1, 3, figsize=(17.5, 5.6), dpi=160)
fig.patch.set_facecolor("#f7f9fb")

# Panel 1: H4 escarpment-asymmetry law (visible asym_ratio vs p95(nohinge)-p95(link4))
ax = axes[0]
ax.set_facecolor("#ffffff")
xs, ys, wids = [], [], []
for r in rows:
    if r["asym_ratio"] == "NA":
        continue
    a = float(r["asym_ratio"])
    d = float(r["p95_nohinge"]) - float(r["p95_link4"])
    xs.append(a); ys.append(d); wids.append(int(r["win_id"]))
cols = ["#2b8a3e" if y < -10 else ("#c92a2a" if y > 10 else "#868e96") for y in ys]
ax.axhline(0, color="#102a43", linewidth=1.0, alpha=0.6)
ax.axvline(7.0, color="#1c7ed6", linewidth=1.4, linestyle="--", label="visible rule asym > 7")
ax.scatter(xs, ys, c=cols, s=48, edgecolor="#102a43", linewidth=0.5, zorder=5)
for x, y, w in zip(xs, ys, wids):
    if w in (3, 4, 6, 24, 44, 45, 50, 51, 52, 53):
        ax.annotate(f"w{w}", (x, y), xytext=(4, 3), textcoords="offset points", fontsize=7.5, color="#102a43")
ax.set_xscale("log")
ax.set_xlabel("Visible escarpment ratio  s_shallow / s_deep  (log)")
ax.set_ylabel("p95(nohinge) - p95(link4)  [m]  (<0 = nohinge wins)")
ax.set_title("H4 law: visible slope asymmetry predicts hinge release\n(80% of oracle gain; survives all 4 spatial splits)", fontweight="bold", fontsize=10)
ax.legend(loc="lower left", fontsize=8.5)
ax.grid(alpha=0.25)

# Panel 2: Remaining dead zone w18-19 (south-central)
ax = axes[1]
ax.set_facecolor("#f0f4f8")
ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.5, label="50 m (L1)"))
ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.5, linestyles="--", label="200 m (L2)"))
ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.2, label="Hidden 100 m (REF)"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/link4.plot", "RECON"), colors="#d9480f", linewidths=1.7, label="link4"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/nohinge_p3.plot", "RECON"), colors="#2b8a3e", linewidths=1.7, label="nohinge_p3"))
for sx, sy, sz in snd:
    if 31.0 <= sx <= 33.0 and 34.8 <= sy <= 36.4:
        ax.scatter([sx], [sy], c="#102a43", s=16, zorder=6)
        ax.annotate(f"{sz:.0f}", (sx, sy), xytext=(3, 2), textcoords="offset points", fontsize=7.5, color="#102a43")
ax.set_title("Remaining dead zone: w18-19 (best 202-219 m)", fontweight="bold", fontsize=10.5)
ax.set_xlabel("East (km)"); ax.set_ylabel("North (km)")
ax.set_xlim(31.1, 32.9); ax.set_ylim(34.9, 36.3)
ax.set_aspect("equal"); ax.legend(loc="lower right", fontsize=8); ax.grid(alpha=0.25)

# Panel 3: Remaining dead zone w24 (narrow 858 m strip, south)
ax = axes[2]
ax.set_facecolor("#f0f4f8")
ax.add_collection(LineCollection(l1, colors="#7a8b99", linewidths=1.5, label="50 m (L1)"))
ax.add_collection(LineCollection(l2, colors="#455a64", linewidths=1.5, linestyles="--", label="200 m (L2)"))
ax.add_collection(LineCollection(ref, colors="#102a43", linewidths=2.2, label="Hidden 100 m (REF)"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/link4.plot", "RECON"), colors="#d9480f", linewidths=1.7, label="link4"))
ax.add_collection(LineCollection(read_segs("data-local/inverse/power0.5.plot", "RECON"), colors="#1c7ed6", linewidths=1.7, label="power0.5"))
for sx, sy, sz in snd:
    if 30.8 <= sx <= 32.5 and 32.6 <= sy <= 34.1:
        ax.scatter([sx], [sy], c="#102a43", s=16, zorder=6)
        ax.annotate(f"{sz:.0f}", (sx, sy), xytext=(3, 2), textcoords="offset points", fontsize=7.5, color="#102a43")
ax.set_title("Remaining dead zone: w24 (182 m in 858 m strip)", fontweight="bold", fontsize=10.5)
ax.set_xlabel("East (km)")
ax.set_xlim(30.9, 32.4); ax.set_ylim(32.7, 34.0)
ax.set_aspect("equal"); ax.legend(loc="upper left", fontsize=8); ax.grid(alpha=0.25)

plt.tight_layout()
plt.savefig("gates/195_inverse_h4.png", dpi=160)
print("saved gates/195_inverse_h4.png")
