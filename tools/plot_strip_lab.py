#!/usr/bin/env python3
"""Strip-lab triptych (#145): hidden-isobath bench, plot only.

Input: stdin (META/PLAN/SECTION rows from `strip_lab`), argv[1] = out.png.
Panels: PLAN (TIN before/after + reconstructed hidden rung), CROSS-strip section, and ALONG-strip
section. Each section panel freezes its own depth axis across before/after/truth. All geometry comes
from C++; this script only draws it.
"""
import sys
from collections import defaultdict

import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D

lines = sys.stdin.read().splitlines()
meta = {}
segs = defaultdict(list)   # tag -> [(x0, y0, x1, y1)]
snd = []                   # (x, y, z, role)
oracle = []                # oracle soundings: (x, y, z)
steiner = []               # inserted Steiner vertices: (x, y, z)
section = defaultdict(list)  # (which, series) -> [(t, z)]
window = None

for ln in lines:
    t = ln.split()
    if not t:
        continue
    if t[0] == "META":
        meta = dict(kv.split("=", 1) for kv in t[1:] if "=" in kv)
    elif t[0] == "PLAN" and len(t) == 6 and t[1] == "WIN":
        window = tuple(map(float, t[2:6]))
    elif t[0] == "PLAN" and len(t) == 6 and t[1] == "SND":
        snd.append(tuple(map(float, t[2:5])) + (float(t[5]),))
    elif t[0] == "PLAN" and len(t) == 5 and t[1] == "ORACLE":
        oracle.append(tuple(map(float, t[2:5])))
    elif t[0] == "PLAN" and len(t) == 5 and t[1] == "STEINER":
        steiner.append(tuple(map(float, t[2:5])))
    elif t[0] == "PLAN" and len(t) == 4:
        segs[t[1]].append(tuple(map(float, t[2:4])))
    elif t[0] == "PLAN" and len(t) == 6:
        segs[t[1]].append(tuple(map(float, t[2:6])))
    elif t[0] == "SECTION" and len(t) == 5:
        section[(t[1], t[2])].append((float(t[3]), float(t[4])))

if window is None:
    raise SystemExit("plot_strip_lab: no PLAN WIN row (stdin is not strip_lab output)")
x0, y0, x1, y1 = window
holdout = float(meta.get("holdout", "0"))
l1 = float(meta.get("l1", "0"))
l2 = float(meta.get("l2", "0"))
have_strip = meta.get("have_strip", "0") == "1"
scene = meta.get("scene", "?")
px, py = float(meta.get("px", "0")), float(meta.get("py", "0"))

fig = plt.figure(figsize=(12.6, 5.8))
gs = fig.add_gridspec(2, 2, width_ratios=[1.25, 1.0], hspace=0.38, wspace=0.18)
ax_p = fig.add_subplot(gs[:, 0])
ax_c = fig.add_subplot(gs[0, 1])
ax_l = fig.add_subplot(gs[1, 1])


def draw_plan(ax):
    ax.set_facecolor("#f7f8fa")
    for xa, ya, xb, yb in segs.get("TINB", []):
        ax.plot([xa, xb], [ya, yb], color="#d7dbe2", lw=0.45, zorder=1)
    for xa, ya, xb, yb in segs.get("TINA", []):
        ax.plot([xa, xb], [ya, yb], color="#2b6cb0", lw=0.6, zorder=2)
    for tag in ("L1", "L2"):
        for xa, ya, xb, yb in segs.get(tag, []):
            ax.plot([xa, xb], [ya, yb], color="#7a8087", lw=1.0, zorder=3)
    for xa, ya, xb, yb in segs.get("LREF", []):
        ax.plot([xa, xb], [ya, yb], color="#2fbf4f", lw=1.5, ls=(0, (5, 3)), zorder=4)
    for xa, ya, xb, yb in segs.get("LREC", []):
        ax.plot([xa, xb], [ya, yb], color="#d43b3b", lw=1.8, zorder=5)
    if steiner:
        sx = [p[0] for p in steiner]
        sy = [p[1] for p in steiner]
        sz = [p[2] for p in steiner]
        sc = ax.scatter(sx, sy, c=sz, s=15, marker="o", cmap="autumn", edgecolors="#301a00",
                        linewidths=0.35, zorder=6)
        ax.figure.colorbar(sc, ax=ax, shrink=0.72, label="inserted z, m")
    if oracle:
        ax.plot([p[0] for p in oracle], [p[1] for p in oracle], "o", color="#7b1fa2",
                ms=2.4, mew=0, zorder=6)
    if snd:
        sx = [s[0] for s in snd if s[3] < 0.5]
        sy = [s[1] for s in snd if s[3] < 0.5]
        ax.plot(sx, sy, ".", color="black", ms=2.2, zorder=6)
        nx = [s[0] for s in snd if s[3] >= 0.5]
        ny = [s[1] for s in snd if s[3] >= 0.5]
        ax.plot(nx, ny, ".", color="#9aa0a6", ms=1.8, zorder=6)
    for tag in ("CROSS", "ALONG"):
        for xa, ya, xb, yb in segs.get(tag, []):
            ax.plot([xa, xb], [ya, yb], color="#b7791f", lw=0.9, ls=":", zorder=7)
    for tag, col in (("Q1", "#805ad5"), ("Q2", "#805ad5")):
        for xx, yy in segs.get(tag, []):
            ax.plot([xx], [yy], "o", color=col, ms=4, zorder=8)
    ax.plot([px], [py], "+", color="black", ms=12, mew=2.2, zorder=9)
    ax.set_xlim(x0, x1)
    ax.set_ylim(y0, y1)
    ax.set_aspect("equal", adjustable="box")
    ax.set_xticks([])
    ax.set_yticks([])
    after = " + after (blue)" if segs.get("TINA") else ""
    ax.set_title(f"PLAN: TIN before (gray){after}, hidden rung", fontsize=9)


draw_plan(ax_p)


def draw_section(ax, which, title):
    for series, color, lw, dash in (("BEFORE", "#4a5568", 1.7, None),
                                    ("AFTER", "#d43b3b", 1.7, None),
                                    ("TRUTH", "#2fbf4f", 1.2, (0, (4, 3)))):
        pts = section.get((which, series), [])
        if pts:
            ts, zs = zip(*pts)
            ax.plot(ts, zs, color=color, lw=lw, ls=dash or "-", label=series.title())
    ax.set_title(title, fontsize=9)
    ax.set_xlabel("distance along section (m)", fontsize=8)
    ax.set_ylabel("depth (m, down)", fontsize=8)
    ax.tick_params(labelsize=7)
    ax.grid(True, color="#e5e7eb", lw=0.6)
    ax.invert_yaxis()
    ax.legend(fontsize=7, loc="best", framealpha=0.85)


draw_section(ax_c, "CROSS", "SECTION across the ladder (normal to q1\u2192q2)")
draw_section(ax_l, "ALONG", "SECTION along the isobath")

if have_strip:
    bracket = f"ladder {l1:g}/{holdout:g}/{l2:g} m"
else:
    bracket = f"holdout {holdout:g} m (unbracketed)"
fig.suptitle(f"Strip lab #{145} \u2014 {scene}: {bracket}", fontsize=11, fontweight="bold")

legend = []
if segs.get("L1") or segs.get("L2"):
    legend.append(Line2D([], [], color="#7a8087", lw=1.2, label="charted ladder"))
if segs.get("LREF"):
    legend.append(Line2D([], [], color="#2fbf4f", lw=1.5, ls=(0, (5, 3)), label="held-out truth"))
if segs.get("LREC"):
    legend.append(Line2D([], [], color="#d43b3b", lw=1.8, label="reconstructed"))
if segs.get("TINB"):
    legend.append(Line2D([], [], color="#d7dbe2", lw=1.2, label="TIN before"))
if segs.get("TINA"):
    legend.append(Line2D([], [], color="#2b6cb0", lw=1.2, label="TIN after"))
legend.append(Line2D([], [], color="#b7791f", lw=1.0, ls=":", label="section cuts"))
if steiner:
    legend.append(Line2D([], [], color="#e66100", marker="o", ls="", ms=5, label=f"inserted ({len(steiner)})"))
if oracle:
    legend.append(Line2D([], [], color="#7b1fa2", marker="o", ls="", ms=4, label=f"oracle ({len(oracle)})"))
legend.append(Line2D([], [], color="black", marker="+", ls="", ms=9, label="probe"))
fig.legend(handles=legend, loc="lower center", ncol=len(legend), fontsize=7.5, frameon=False,
           bbox_to_anchor=(0.5, -0.005))
fig.subplots_adjust(bottom=0.12)
fig.savefig(sys.argv[1], dpi=110)
print(f"wrote {sys.argv[1]}: {len(segs.get('LREC', []))} recon segments, "
      f"{len(section.get(('CROSS', 'BEFORE'), []))} cross samples")
