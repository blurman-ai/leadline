#!/usr/bin/env python3
"""Render the Stage 1 gate: sparse chart over a hillshade of the hidden truth.

Plotting ONLY (CLAUDE.md: logic stays in C++). Reads two files exported by
`leadline stage1`:
  - truth.grid   dense ground-truth depth field (header + values)
  - sparse.chart sparse chart input (META + CONTOUR/SOUNDING/DEPARE/WALL blocks)

Usage: render_stage1.py <truth.grid> <sparse.chart> <out.png>
"""
import sys

import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import matplotlib.cm as cm  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402
from matplotlib.colors import LightSource, Normalize  # noqa: E402

from chartio import parse_chart, seg_lines  # noqa: E402


def load_truth(path):
    with open(path) as f:
        nx, ny, x0, y0, dx, dy = f.readline().split()
    nx, ny = int(nx), int(ny)
    x0, y0, dx, dy = float(x0), float(y0), float(dx), float(dy)
    z = np.loadtxt(path, skiprows=1).reshape(ny, nx)
    extent = [x0, x0 + (nx - 1) * dx, y0, y0 + (ny - 1) * dy]
    return z, extent, dx, dy


def main():
    truth_path, chart_path, out_path = sys.argv[1], sys.argv[2], sys.argv[3]
    z, extent, dx, dy = load_truth(truth_path)
    chart = parse_chart(chart_path)

    fig, ax = plt.subplots(figsize=(8.2, 8.2))
    ls = LightSource(azdeg=315, altdeg=45)
    # Adaptive vert_exag: barely visible relief (deep basin over km) highlight stronger.
    zr = max(float(z.max() - z.min()), 1e-6)
    diag = ((extent[1] - extent[0]) ** 2 + (extent[3] - extent[2]) ** 2) ** 0.5
    vert_exag = max(1.0, min(60.0, 0.08 * diag / zr))
    rgb = ls.shade(z, cmap=plt.cm.Blues, blend_mode="soft", vert_exag=vert_exag, dx=dx, dy=dy)
    ax.imshow(rgb, extent=extent, origin="lower", aspect="equal")

    # Color isobath by its level (works for any depths, not just 10/15/20).
    levels = sorted({lv for lv, _ in chart["contours"]})
    lnorm = Normalize(vmin=min(levels), vmax=max(levels)) if len(levels) > 1 else Normalize(0, 1)
    for level, segs in chart["contours"]:
        color = cm.viridis(lnorm(level)) if len(levels) > 1 else "#6a51a3"
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors=[color],
                                         linewidths=1.2, label=f"isobath {level:g} m"))
    for zmin, zmax, segs in chart["depare"]:
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors="#d62728", linewidths=2.4,
                                         linestyles="dashed", alpha=0.8, label=f"DEPARE {int(zmin)}-{int(zmax)} m"))

    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    sx = [ox + gx / s for gx, gy, d in chart["soundings"]]
    sy = [oy + gy / s for gx, gy, d in chart["soundings"]]
    ax.scatter(sx, sy, s=7, c="black", marker="o", label="soundings", zorder=5)
    for gx, gy, depth in chart["soundings"]:
        ax.text(ox + gx / s + 6, oy + gy / s + 6, f"{depth:.0f}", fontsize=5, color="black", zorder=6)

    for pts in chart["walls"]:
        wx = [ox + gx / s for gx, gy in pts]
        wy = [oy + gy / s for gx, gy in pts]
        ax.plot(wx, wy, color="black", linewidth=4.0, solid_capstyle="round", label="wall / quay", zorder=4)

    sm = plt.cm.ScalarMappable(cmap=plt.cm.Blues, norm=Normalize(vmin=float(z.min()), vmax=float(z.max())))
    fig.colorbar(sm, ax=ax, shrink=0.72, label="hidden ground-truth depth, m")

    ax.set_xlim(extent[0], extent[1])
    ax.set_ylim(extent[2], extent[3])
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    title = sys.argv[4] if len(sys.argv) > 4 else "Stage 1 — sparse chart over hidden-truth hillshade"
    ax.set_title(title)
    ax.legend(loc="upper right", fontsize=7, framealpha=0.92)
    default_caption = "Synthetic data, advisory illustration — not a navigational product."
    caption = sys.argv[5] if len(sys.argv) > 5 else default_caption
    fig.text(0.5, 0.005, caption, ha="center", fontsize=7, style="italic")
    fig.savefig(out_path, dpi=130, bbox_inches="tight")
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main()
