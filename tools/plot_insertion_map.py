#!/usr/bin/env python3
"""Map of chart inputs and inserted Steiner points, plot only.

Reads the source .chart plus strip_lab stdout rows (`PLAN STEINER x y z`) and draws the
input contours/soundings/coastline with inserted points overlaid. Geometry is not recomputed here.

Usage: plot_insertion_map.py <chart> <strip_lab_rows> <out.png> [title] [--win x0 y0 x1 y1]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.cm as cm
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.colors import Normalize
from matplotlib.lines import Line2D

from chartio import parse_chart, seg_lines


def read_steiners(path):
    out = []
    for line in open(path):
        t = line.split()
        if len(t) == 5 and t[0] == "PLAN" and t[1] == "STEINER":
            out.append(tuple(map(float, t[2:5])))
    return out


def main():
    chart_path, rows_path, out_path = sys.argv[1:4]
    title = sys.argv[4] if len(sys.argv) > 4 else "inserted Steiner points"
    win = None
    if "--win" in sys.argv:
        i = sys.argv.index("--win")
        win = tuple(map(float, sys.argv[i + 1:i + 5]))
    chart = parse_chart(chart_path)
    steiners = read_steiners(rows_path)
    sx, sy, ox, oy = chart["scaleX"], chart["scaleY"], chart["ox"], chart["oy"]

    depths = [lv for lv, _ in chart["contours"]]
    depths += [z for _x, _y, z in chart["soundings"]]
    depths += [z for _x, _y, z in steiners]
    norm = Normalize(vmin=min(depths), vmax=max(depths)) if depths else Normalize(0, 1)

    fig, ax = plt.subplots(figsize=(10.5, 10.5))
    ax.set_facecolor("#f7f8fa")

    if chart["land"]:
        land = []
        for block in chart["land"]:
            land.extend([[(ox + ax_ / sx, oy + ay_ / sy), (ox + bx_ / sx, oy + by_ / sy)]
                         for ax_, ay_, bx_, by_ in block])
        ax.add_collection(LineCollection(land, colors="#2f2f2f", linewidths=1.1, zorder=2))
    for level, segs in chart["contours"]:
        color = cm.viridis(norm(level))
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors=[color], linewidths=0.75, zorder=3))

    if chart["soundings"]:
        xs = [ox + x / sx for x, _y, _z in chart["soundings"]]
        ys = [oy + y / sy for _x, y, _z in chart["soundings"]]
        zs = [z for _x, _y, z in chart["soundings"]]
        ax.scatter(xs, ys, c=zs, cmap="viridis", norm=norm, s=5, marker="o", edgecolors="none",
                   alpha=0.8, zorder=4)
    if steiners:
        xs = [p[0] for p in steiners]
        ys = [p[1] for p in steiners]
        zs = [p[2] for p in steiners]
        ax.scatter(xs, ys, c=zs, cmap="viridis", norm=norm, s=24, marker="o", edgecolors="#ff2d00",
                   linewidths=0.7, zorder=5)

    sm = plt.cm.ScalarMappable(cmap="viridis", norm=norm)
    fig.colorbar(sm, ax=ax, shrink=0.72, label="depth, m")
    ax.set_aspect("equal", adjustable="box")
    ax.autoscale_view()
    if win is not None:
        ax.set_xlim(win[0], win[2])
        ax.set_ylim(win[1], win[3])
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    ax.set_title(f"{title}: {len(steiners)} inserted points")
    legend = [
        Line2D([], [], color="#2f2f2f", lw=1.2, label="coast/land boundary"),
        Line2D([], [], color="#238b45", lw=1.0, label="input contours"),
        Line2D([], [], color="#555555", marker="o", ls="", ms=4, label="input soundings"),
        Line2D([], [], color="#ff2d00", marker="o", ls="", ms=6, markerfacecolor="#fdd0a2",
               label=f"inserted ({len(steiners)})"),
    ]
    ax.legend(handles=legend, loc="best", fontsize=8, framealpha=0.9)
    fig.savefig(out_path, dpi=150, bbox_inches="tight")
    print(f"wrote {out_path}: {len(steiners)} inserted points")


if __name__ == "__main__":
    main()
