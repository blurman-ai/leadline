#!/usr/bin/env python3
"""Top-down classifier map of a real ENC chart: TIN faces tinted by geomorph label
(Slope/Channel/Pit/Bank/Ridge/Flat), with coastline (walls), isobaths coloured by depth
+ value labels, and soundings. Advisory illustration, not for navigation.

Plotting only (CLAUDE.md): geometry/labels come from C++ (faces.csv via inspect_at --mapdump)
and the .chart file; this script only draws.

Usage: render_chart_map.py <in.chart> <faces.csv> <out.png> [title]
"""
import csv
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.cm as cm  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection, PolyCollection  # noqa: E402
from matplotlib.colors import Normalize  # noqa: E402
from matplotlib.patches import Patch  # noqa: E402

from chartio import parse_chart, seg_lines  # noqa: E402

# Classifier palette (top-down fill). Slope/Flat are muted backdrop; features pop.
LABEL_COLOR = {
    "Slope": "#d9d9d9",
    "Flat": "#f2f2f2",
    "Channel": "#3182bd",   # blue trough
    "Pit": "#08306b",       # dark blue closed deep
    "Bank": "#fec44f",      # tan/yellow shoal
    "Ridge": "#e6550d",     # orange elongated shoal
    "Wall": "#d62728",
    "Unknown": "#ffffff",
}


def read_faces(path):
    polys, colors, counts = [], [], {}
    with open(path) as fh:
        for r in csv.DictReader(fh):
            lab = r["label"]
            counts[lab] = counts.get(lab, 0) + 1
            polys.append([(float(r["ax"]), float(r["ay"])), (float(r["bx"]), float(r["by"])),
                          (float(r["cx"]), float(r["cy"]))])
            colors.append(LABEL_COLOR.get(lab, "#ffffff"))
    return polys, colors, counts


def draw_isobaths(ax, fig, chart):
    levels = sorted({lv for lv, _ in chart["contours"]})
    if not levels:
        return
    lnorm = Normalize(vmin=min(levels), vmax=max(levels)) if len(levels) > 1 else Normalize(0, 1)
    for level, segs in chart["contours"]:
        color = cm.viridis(lnorm(level)) if len(levels) > 1 else "#238b45"
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors=[color], linewidths=0.7, zorder=3))
    if len(levels) > 1:
        sm = plt.cm.ScalarMappable(cmap=cm.viridis, norm=lnorm)
        fig.colorbar(sm, ax=ax, shrink=0.7, label="isobath depth, m")


def main():
    chart = parse_chart(sys.argv[1])
    polys, colors, counts = read_faces(sys.argv[2])
    out = sys.argv[3]
    title = sys.argv[4] if len(sys.argv) > 4 else "ENC classifier map"

    fig, ax = plt.subplots(figsize=(11.0, 10.0))
    ax.set_facecolor("#eef3f7")
    # thin face edges so a big monochrome region reads as one coarse triangle (sparse data), not a feature
    ax.add_collection(PolyCollection(polys, facecolors=colors, edgecolors="#ffffff", linewidths=0.15, zorder=1))

    draw_isobaths(ax, fig, chart)

    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    # isobath value labels: one per contour polyline, at its midpoint
    for level, segs in chart["contours"]:
        if segs:
            gx, gy = segs[len(segs) // 2][0], segs[len(segs) // 2][1]
            ax.text(ox + gx / s, oy + gy / s, f"{level:g}", fontsize=5, color="#222", zorder=6,
                    ha="center", va="center")
    # soundings (sparse depth values)
    snd = chart["soundings"]
    step = max(1, len(snd) // 400)
    for gx, gy, d in snd[::step]:
        ax.text(ox + gx / s, oy + gy / s, f"{d:g}", fontsize=3.5, color="#333", zorder=5, ha="center")
    # coastline / walls
    for pts in chart["walls"]:
        ax.plot([ox + gx / s for gx, gy in pts], [oy + gy / s for gx, gy in pts],
                color=LABEL_COLOR["Wall"], linewidth=1.6, zorder=4)

    ax.set_aspect("equal")
    ax.autoscale()
    order = ["Channel", "Pit", "Bank", "Ridge", "Slope", "Flat", "Unknown"]
    legend = [Patch(facecolor=LABEL_COLOR[k], edgecolor="#888", label=f"{k} {counts.get(k, 0)}")
              for k in order if counts.get(k, 0)]
    legend.append(Patch(facecolor=LABEL_COLOR["Wall"], label="Wall/coast"))
    ax.legend(handles=legend, loc="upper right", fontsize=7, framealpha=0.93, title="geomorph faces")
    ax.set_title(title)
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    fig.text(0.5, 0.005, "Advisory reconstruction from public NOAA ENC (S-57) — NOT for navigation.",
             ha="center", fontsize=7, style="italic")
    fig.savefig(out, dpi=140, bbox_inches="tight")
    plt.close(fig)
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
