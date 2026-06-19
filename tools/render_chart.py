#!/usr/bin/env python3
"""Render a leadline sparse.chart on its own (no truth hillshade) — for real ENC charts.

Plotting only (CLAUDE.md). Reads the chart via the shared chartio parser.

Usage: render_chart.py <in.chart> <out.png> [title]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import matplotlib.cm as cm  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402
from matplotlib.colors import Normalize  # noqa: E402

from chartio import parse_chart, seg_lines  # noqa: E402


def main():
    chart = parse_chart(sys.argv[1])
    out = sys.argv[2]
    title = sys.argv[3] if len(sys.argv) > 3 else "Real NOAA ENC chart objects (S-57)"

    fig, ax = plt.subplots(figsize=(9.0, 9.0))
    ax.set_facecolor("#eef3f7")

    for _zmin, _zmax, segs in chart["depare"]:
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors="#aeb8c2", linewidths=0.4, alpha=0.7))

    levels = sorted({lv for lv, _ in chart["contours"]})
    lnorm = Normalize(vmin=min(levels), vmax=max(levels)) if len(levels) > 1 else Normalize(0, 1)
    for level, segs in chart["contours"]:
        color = cm.viridis(lnorm(level)) if len(levels) > 1 else "#238b45"
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors=[color], linewidths=0.8))

    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    sx = [ox + gx / s for gx, gy, d in chart["soundings"]]
    sy = [oy + gy / s for gx, gy, d in chart["soundings"]]
    ax.scatter(sx, sy, s=1.5, c="#222222", marker=".", label=f"{len(sx)} soundings", zorder=5)

    for pts in chart["walls"]:
        wx = [ox + gx / s for gx, gy in pts]
        wy = [oy + gy / s for gx, gy in pts]
        ax.plot(wx, wy, color="black", linewidth=0.8, zorder=4)

    ax.set_aspect("equal")
    ax.autoscale()
    if len(levels) > 1:
        sm = plt.cm.ScalarMappable(cmap=cm.viridis, norm=lnorm)
        fig.colorbar(sm, ax=ax, shrink=0.72, label="contour depth, m")
    ax.set_title(title)
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    ax.legend(loc="upper right", fontsize=7, framealpha=0.92)
    fig.text(0.5, 0.005, "Real NOAA ENC (S-57) chart objects — advisory illustration, not for navigation.",
             ha="center", fontsize=7, style="italic")
    fig.savefig(out, dpi=130, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
