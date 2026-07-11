#!/usr/bin/env python3
"""Point-lab window eye (#122): a ~400 px crop around ONE inserted point.
Background = geomorph(after) - truth diff (RdBu, 0-centered); naive mid-isobath BEFORE (gray) and
AFTER (red); truth mid-isobath (green dashed); the inserted point (black +).
Plotting only. Input: stdin (GRID + tagged segments from point_lab stdout), argv[1] = out.png."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D

lines = sys.stdin.read().splitlines()
nx, ny = map(int, lines[0].split()[1:3])
g = np.array([list(map(float, lines[1 + k].split())) for k in range(nx * ny)])
X, Y, D = (g[:, c].reshape(ny, nx) for c in range(3))
vmax = max(abs(D.min()), abs(D.max()), 1e-6)

fig, ax = plt.subplots(figsize=(4.2, 4.2))
ax.imshow(D, cmap="RdBu_r", origin="lower", vmin=-vmax, vmax=vmax,
          extent=[X.min(), X.max(), Y.min(), Y.max()], aspect="equal", alpha=0.85)
STYLE = {"NB": ("0.45", 1.0, None), "NA": ("#d43b3b", 1.4, None), "T": ("#2fbf4f", 1.6, (4, 3))}
for ln in lines[1 + nx * ny:]:
    t = ln.split()
    if t and t[0] in STYLE:
        color, lw, dash = STYLE[t[0]]
        x0, y0, x1, y1 = map(float, t[1:5])
        ax.plot([x0, x1], [y0, y1], "-", color=color, lw=lw, dashes=dash or (None, None))
    elif t and t[0] == "PT":
        px, py, pz = map(float, t[1:4])
        ax.plot([px], [py], "+", color="black", ms=14, mew=2.5)
        ax.annotate(f"z={pz:.2f}", (px, py), fontsize=8, fontweight="bold",
                    xytext=(6, 6), textcoords="offset points")
ax.legend(handles=[Line2D([], [], color=STYLE[t][0], lw=2, dashes=STYLE[t][2] or (None, None), label=n)
                   for t, n in [("NB", "naive before"), ("NA", "naive after"), ("T", "truth")]]
          + [Line2D([], [], color="black", marker="+", ls="", ms=10, label="inserted")],
          loc="lower left", fontsize=7, framealpha=0.85)
ax.set_title("Point microscope: geo(after)-truth + mid-isobath before/after", fontsize=9)
ax.set_xticks([])
ax.set_yticks([])
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=100)
print(f"wrote {sys.argv[1]}: grid {nx}x{ny} vmax={vmax:.3f}")
