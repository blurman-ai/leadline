#!/usr/bin/env python3
"""Top-down classifier map of a real ENC chart. Areal form-classes (Slope/Flat, and Channel/Ridge where
the mesh resolves them) are tinted TIN faces; Pit and Bank are point-type forms drawn as VERTEX markers
(deepest = pit floor, shallowest = bank crest). Coastline (walls), isobaths coloured by depth + value
labels, and soundings overlaid. Advisory illustration, not for navigation.

Plotting only (CLAUDE.md): geometry, labels and the per-face "supported" flag come from C++
(faces.csv + points.csv via inspect_at --mapdump) and the .chart file; this script only draws.

Usage: render_chart_map.py <in.chart> <faces.csv> <out.png> [title]
       (points.csv is read from the same directory as faces.csv if present)
"""
import csv
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.cm as cm  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection, PolyCollection  # noqa: E402
from matplotlib.colors import Normalize  # noqa: E402
from matplotlib.lines import Line2D  # noqa: E402
from matplotlib.patches import Patch  # noqa: E402

from chartio import parse_chart, seg_lines  # noqa: E402

# Areal form-class fills. Slope/Flat are the muted backdrop; supported Channel/Ridge pop.
LABEL_COLOR = {
    "Slope": "#d9d9d9",
    "Flat": "#f2f2f2",
    "Channel": "#3182bd",   # blue trough
    "Ridge": "#e6550d",     # orange elongated shoal
    "Wall": "#d62728",
}
# A feature face the mesh can't resolve (coarse/sliver), or a Pit/Bank face (shown as a point) -> backdrop.
MUTED = "#e8e8e8"
# Point-type forms: Pit floor (down-triangle, sinks), Bank crest (up-triangle, rises).
POINT_STYLE = {
    "Pit": ("#08306b", "v"),
    "Bank": ("#fec44f", "^"),
}


def face_display(label, supported):
    """(fill colour, legend key) for one face. Channel/Ridge tint only where the mesh supports them."""
    if label in ("Slope", "Flat"):
        return LABEL_COLOR[label], label
    if label in ("Channel", "Ridge") and supported:
        return LABEL_COLOR[label], label
    return MUTED, "coarse/point"


def read_faces(path):
    polys, colors, counts = [], [], {}
    with open(path) as fh:
        for r in csv.DictReader(fh):
            col, key = face_display(r["label"], r.get("supported", "1") == "1")
            counts[key] = counts.get(key, 0) + 1
            polys.append([(float(r["ax"]), float(r["ay"])), (float(r["bx"]), float(r["by"])),
                          (float(r["cx"]), float(r["cy"]))])
            colors.append(col)
    return polys, colors, counts


def read_points(path):
    """points.csv (x,y,label) -> {label: [(x,y), ...]}; empty if the file is absent (old dumps)."""
    pts = {}
    if not os.path.exists(path):
        return pts
    with open(path) as fh:
        for r in csv.DictReader(fh):
            pts.setdefault(r["label"], []).append((float(r["x"]), float(r["y"])))
    return pts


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


def draw_points(ax, pts):
    for label, xy in pts.items():
        if label not in POINT_STYLE or not xy:
            continue
        color, marker = POINT_STYLE[label]
        ax.scatter([p[0] for p in xy], [p[1] for p in xy], s=22, c=color, marker=marker,
                   edgecolors="#ffffff", linewidths=0.4, zorder=7)


def build_legend(counts, pts):
    order = ["Channel", "Ridge", "Slope", "Flat"]
    legend = [Patch(facecolor=LABEL_COLOR[k], edgecolor="#888", label=f"{k} {counts.get(k, 0)}")
              for k in order if counts.get(k, 0)]
    for label in ("Pit", "Bank"):
        if pts.get(label):
            color, marker = POINT_STYLE[label]
            legend.append(Line2D([0], [0], marker=marker, color="none", markerfacecolor=color,
                                  markeredgecolor="#fff", markersize=8, label=f"{label} {len(pts[label])}"))
    if counts.get("coarse/point"):
        legend.append(Patch(facecolor=MUTED, edgecolor="#888", label=f"coarse/point {counts['coarse/point']}"))
    legend.append(Patch(facecolor=LABEL_COLOR["Wall"], label="Wall/coast"))
    return legend


def draw_overlays(ax, chart):
    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    for level, segs in chart["contours"]:  # isobath value label at each polyline midpoint
        if segs:
            gx, gy = segs[len(segs) // 2][0], segs[len(segs) // 2][1]
            ax.text(ox + gx / s, oy + gy / s, f"{level:g}", fontsize=5, color="#222", zorder=6,
                    ha="center", va="center")
    snd = chart["soundings"]
    step = max(1, len(snd) // 400)
    for gx, gy, d in snd[::step]:
        ax.text(ox + gx / s, oy + gy / s, f"{d:g}", fontsize=3.5, color="#333", zorder=5, ha="center")
    for pts in chart["walls"]:
        ax.plot([ox + gx / s for gx, gy in pts], [oy + gy / s for gx, gy in pts],
                color=LABEL_COLOR["Wall"], linewidth=1.6, zorder=4)


def main():
    chart = parse_chart(sys.argv[1])
    polys, colors, counts = read_faces(sys.argv[2])
    pts = read_points(os.path.join(os.path.dirname(sys.argv[2]), "points.csv"))
    out = sys.argv[3]
    title = sys.argv[4] if len(sys.argv) > 4 else "ENC classifier map"

    fig, ax = plt.subplots(figsize=(11.0, 10.0))
    ax.set_facecolor("#eef3f7")
    # thin face edges so a big monochrome region reads as one coarse triangle, not a feature
    ax.add_collection(PolyCollection(polys, facecolors=colors, edgecolors="#ffffff", linewidths=0.15, zorder=1))
    draw_isobaths(ax, fig, chart)
    draw_overlays(ax, chart)
    draw_points(ax, pts)

    ax.set_aspect("equal")
    ax.autoscale()
    ax.legend(handles=build_legend(counts, pts), loc="upper right", fontsize=7, framealpha=0.93,
              title="geomorph: faces + pit/bank pts")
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
