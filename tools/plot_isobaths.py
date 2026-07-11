#!/usr/bin/env python3
"""Isobath-eye gate plot: truth hillshade + chart isobaths (C, gray) + mid-level isobaths of the
naive TIN (N, blue), the geomorph surface (G, red) and the truth (T, green dashed).
Plotting only. Input: stdin (GRID + tagged segments), argv[1] = out.png."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource
from matplotlib.lines import Line2D

lines = sys.stdin.read().splitlines()
fig, ax = plt.subplots(figsize=(8.0, 7.5))
nx, ny = map(int, lines[0].split()[1:3])
g = np.array([list(map(float, lines[1 + k].split())) for k in range(nx * ny)])
X = g[:, 0].reshape(ny, nx)
Y = g[:, 1].reshape(ny, nx)
Z = g[:, 2].reshape(ny, nx)
ls = LightSource(azdeg=315, altdeg=40)
ax.imshow(ls.hillshade(-Z, vert_exag=6, dx=1, dy=1), cmap="gray", origin="lower",
          extent=[X.min(), X.max(), Y.min(), Y.max()], alpha=0.85)
STYLE = {  # tag -> (color, linewidth, alpha, dashes)
    "C": ("0.35", 0.9, 0.8, None),
    "N": ("#3b6fd4", 1.1, 0.95, None),
    "G": ("#d43b3b", 1.1, 0.95, None),
    "H": ("#e8961f", 1.2, 0.95, None),
    "T": ("#2fbf4f", 1.2, 0.9, (4, 3)),
}
counts = {t: 0 for t in STYLE}
labels = {}  # (tag, level) -> leftmost segment start, for depth labels on C and T
for ln in lines[1 + nx * ny:]:
    t = ln.split()
    if not t or t[0] not in STYLE:
        continue
    x0, y0, x1, y1 = map(float, t[1:5])
    color, lw, alpha, dash = STYLE[t[0]]
    ax.plot([x0, x1], [y0, y1], "-", color=color, lw=lw, alpha=alpha,
            dashes=dash if dash else (None, None))
    counts[t[0]] += 1
    if len(t) >= 6 and t[0] in ("C", "T"):
        key = (t[0], t[5])
        if key not in labels or x0 < labels[key][0]:
            labels[key] = (x0, y0)
for (tag, level), (x, y) in labels.items():
    ax.annotate(f"{float(level):g}", (x, y), fontsize=7, fontweight="bold",
                color=STYLE[tag][0], ha="right", va="center",
                bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none", alpha=0.7))
ax.legend(handles=[Line2D([], [], color=STYLE[t][0], lw=2, dashes=STYLE[t][3] or (None, None),
                          label=f"{n} {counts[t]} segs")
                   for t, n in [("C", "chart"), ("N", "naive mid"), ("G", "geomorph mid"),
                                ("H", "HSS prior mid"), ("T", "truth mid")]],
          loc="lower left", fontsize=8, framealpha=0.85)
ax.set_title("Isobath eye: mid-levels between chart rungs (cartographer's verdict surface)")
ax.set_xticks([])
ax.set_yticks([])
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=110)
print(f"wrote {sys.argv[1]}: " + " ".join(f"{t}={n}" for t, n in counts.items()))
