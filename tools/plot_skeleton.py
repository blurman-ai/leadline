#!/usr/bin/env python3
"""Gate contour-skeleton (083-A): hillshade of analytical seabed + contours (gray) + medial axis (red).
Plotting only. Input: stdin (GRID + segments K/S), argv[1]=out.png."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource

lines = sys.stdin.read().splitlines()
fig, ax = plt.subplots(figsize=(7.5, 7.0))
if lines[0].startswith("BOUNDS"):  # real .chart: no DEM — plain white background over the contour extent
    xmn, ymn, xmx, ymx = map(float, lines[0].split()[1:5])
    ax.set_xlim(xmn, xmx)
    ax.set_ylim(ymn, ymx)
    ax.set_facecolor("white")
    segs = lines[1:]
else:  # GRID: analytic DEM hillshade
    nx, ny = map(int, lines[0].split()[1:3])
    g = np.array([list(map(float, lines[1 + k].split())) for k in range(nx * ny)])
    X = g[:, 0].reshape(ny, nx)
    Y = g[:, 1].reshape(ny, nx)
    Z = g[:, 2].reshape(ny, nx)
    segs = lines[1 + nx * ny:]
    ls = LightSource(azdeg=315, altdeg=40)
    ax.imshow(ls.hillshade(-Z, vert_exag=6, dx=1, dy=1), cmap="gray", origin="lower",
              extent=[X.min(), X.max(), Y.min(), Y.max()])
nk = npl = nv = 0
for ln in segs:
    t = ln.split()
    if not t:
        continue
    if t[0] == "K":
        x0, y0, x1, y1 = map(float, t[1:5])
        ax.plot([x0, x1], [y0, y1], "-", color="0.55", lw=0.8, alpha=0.7)
        nk += 1
    elif t[0] == "P":  # thinned axis polyline: line + vertex markers
        xs = list(map(float, t[1::2]))
        ys = list(map(float, t[2::2]))
        ax.plot(xs, ys, "-", color="red", lw=1.6, alpha=0.95)
        ax.plot(xs, ys, "o", color="red", ms=3.0, alpha=0.95)
        npl += 1
        nv += len(xs)
    elif t[0] == "T":  # held-out truth: analytic channel centerline (validation overlay, not pipeline)
        xs = list(map(float, t[1::2]))
        ys = list(map(float, t[2::2]))
        ax.plot(xs, ys, "--", color="lime", lw=1.2, alpha=0.85, zorder=3)
    elif t[0] == "A":  # deep anchor: channel-bottom pocket's deepest visible sounding (thalweg target)
        ax_, ay_, tgt = map(float, t[1:4])
        ax.plot([ax_], [ay_], marker="v", color="cyan", ms=7.0, mec="black", mew=0.5, zorder=5)
        ax.annotate(f"{tgt:.0f}", (ax_, ay_), color="cyan", fontsize=6, xytext=(3, 3),
                    textcoords="offset points")
    elif t[0] == "S":  # chart sounding (cartographic depth mark): position + depth label
        sx, sy, sz = map(float, t[1:4])
        ax.plot([sx], [sy], marker=".", color="darkorange", ms=5.0, zorder=4)
        ax.annotate(f"{sz:.1f}", (sx, sy), color="darkorange", fontsize=5, xytext=(2, 2),
                    textcoords="offset points")
    elif t[0] == "F":  # flat-face class (floodFlatClass): 1 = pit/channel-bottom (blue), 2 = bank top (white)
        fx, fy, fc = float(t[1]), float(t[2]), int(t[3])
        ax.plot([fx], [fy], marker=".", color="royalblue" if fc == 1 else "white", ms=2.0,
                alpha=0.5, zorder=2)
ax.set_title(f"Contour-skeleton: {npl} axes, {nv} vertices (points) between isobaths over seabed")
ax.set_xticks([])
ax.set_yticks([])
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=110)
print(f"wrote {sys.argv[1]}: polylines={npl} vertices={nv} contour_segs={nk}")
