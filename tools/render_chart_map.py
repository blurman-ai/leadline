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
# Data-direct channel/ridge from contour bends (rule of V's): channel = blue x, ridge = orange +.
CREN_STYLE = {
    "Channel": ("#08519c", "x"),
    "Ridge": ("#a63603", "+"),
}


def face_class(label, supported):
    """(category, fill colour, legend key). category drives how it is drawn:
       'solid'     = confidently classified (Slope/Flat, or a data-supported Channel/Ridge);
       'uncertain' = a Channel/Ridge FORM the data can't confirm (corridor sees it, bracket doesn't) -> hatched;
       'muted'     = represented elsewhere (Pit/Bank as points) or Unknown -> neutral backdrop."""
    if label in ("Slope", "Flat"):
        return "solid", LABEL_COLOR[label], label
    if label in ("Channel", "Ridge"):
        if supported:
            return "solid", LABEL_COLOR[label], label
        return "uncertain", LABEL_COLOR[label], "uncertain"
    return "muted", MUTED, "coarse/point"


def read_faces(path):
    cats = {"solid": ([], []), "uncertain": ([], []), "muted": ([], [])}
    counts = {}
    with open(path) as fh:
        for r in csv.DictReader(fh):
            cat, col, key = face_class(r["label"], r.get("supported", "1") == "1")
            counts[key] = counts.get(key, 0) + 1
            poly = [(float(r["ax"]), float(r["ay"])), (float(r["bx"]), float(r["by"])),
                    (float(r["cx"]), float(r["cy"]))]
            cats[cat][0].append(poly)
            cats[cat][1].append(col)
    return cats, counts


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


def read_crenulations(path):
    """crenulations.csv (x,y,type,level,angle) -> {type: [(x,y)]}; empty if absent."""
    crens = {}
    if not os.path.exists(path):
        return crens
    with open(path) as fh:
        for r in csv.DictReader(fh):
            crens.setdefault(r["type"], []).append((float(r["x"]), float(r["y"])))
    return crens


def draw_crenulations(ax, crens):
    for label, xy in crens.items():
        if label not in CREN_STYLE or not xy:
            continue
        color, marker = CREN_STYLE[label]
        ax.scatter([p[0] for p in xy], [p[1] for p in xy], s=16, c=color, marker=marker,
                   linewidths=0.7, zorder=8)


# Typed contour medial axis (083): channel axis (trough centreline) vs ridge axis (crest centreline).
# High-contrast vs the muted face fills so the axis reads as a line, not a fill.
SKEL_STYLE = {"Channel": "#00e5ff", "Ridge": "#ff2bd6"}


def read_skeleton(path):
    """skeleton.csv (ax,ay,bx,by,type) -> {type: [segments]}; empty if absent."""
    skel = {}
    if not os.path.exists(path):
        return skel
    with open(path) as fh:
        for r in csv.DictReader(fh):
            skel.setdefault(r.get("type", "transit"), []).append(
                [(float(r["ax"]), float(r["ay"])), (float(r["bx"]), float(r["by"]))])
    return skel


def draw_skeleton(ax, skel):
    for t, segs in skel.items():
        if t in SKEL_STYLE and segs:
            ax.add_collection(LineCollection(segs, colors=[SKEL_STYLE[t]], linewidths=2.2, zorder=9))


def build_legend(counts, pts, crens):
    order = ["Channel", "Ridge", "Slope", "Flat"]
    legend = [Patch(facecolor=LABEL_COLOR[k], edgecolor="#888", label=f"{k} {counts.get(k, 0)}")
              for k in order if counts.get(k, 0)]
    for label in ("Pit", "Bank"):
        if pts.get(label):
            color, marker = POINT_STYLE[label]
            legend.append(Line2D([0], [0], marker=marker, color="none", markerfacecolor=color,
                                  markeredgecolor="#fff", markersize=8, label=f"{label} {len(pts[label])}"))
    if counts.get("uncertain"):
        legend.append(Patch(facecolor="#bdbdbd", hatch="////", edgecolor="#888",
                            label=f"uncertain feature {counts['uncertain']}"))
    for label in ("Channel", "Ridge"):
        if crens.get(label):
            color, marker = CREN_STYLE[label]
            legend.append(Line2D([0], [0], marker=marker, color="none", markeredgecolor=color,
                                  markersize=8, label=f"{label}? bend, ambig {len(crens[label])}"))
    if counts.get("coarse/point"):
        legend.append(Patch(facecolor=MUTED, edgecolor="#888", label=f"backdrop {counts['coarse/point']}"))
    legend.append(Patch(facecolor=LABEL_COLOR["Wall"], label="Wall/coast"))
    return legend


def draw_overlays(ax, chart):
    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    for level, segs in chart["contours"]:  # isobath value label at each polyline midpoint
        if segs:
            gx, gy = segs[len(segs) // 2][0], segs[len(segs) // 2][1]
            ax.text(ox + gx / s, oy + gy / s, f"{level:g}", fontsize=5, color="#222", zorder=6,
                    ha="center", va="center", clip_on=True)
    snd = chart["soundings"]
    step = max(1, len(snd) // 400)
    for gx, gy, d in snd[::step]:
        ax.text(ox + gx / s, oy + gy / s, f"{d:g}", fontsize=3.5, color="#333", zorder=5, ha="center", clip_on=True)
    for pts in chart["walls"]:
        ax.plot([ox + gx / s for gx, gy in pts], [oy + gy / s for gx, gy in pts],
                color=LABEL_COLOR["Wall"], linewidth=1.6, zorder=4, clip_on=True)
    for segs in chart.get("land", []):  # LNDARE land-boundary = coastline (many charts have no COALNE/WALL)
        ax.add_collection(LineCollection(seg_lines(segs, chart), colors=[LABEL_COLOR["Wall"]],
                                         linewidths=1.0, zorder=4))


def main():
    chart = parse_chart(sys.argv[1])
    cats, counts = read_faces(sys.argv[2])
    dump_dir = os.path.dirname(sys.argv[2])
    pts = read_points(os.path.join(dump_dir, "points.csv"))
    crens = read_crenulations(os.path.join(dump_dir, "crenulations.csv"))
    skel = read_skeleton(os.path.join(dump_dir, "skeleton.csv"))
    out = sys.argv[3]
    title = sys.argv[4] if len(sys.argv) > 4 else "ENC classifier map"

    fig, ax = plt.subplots(figsize=(10.0, 9.0) if len(sys.argv) > 5 else (11.0, 10.0))
    ax.set_facecolor("#eef3f7")
    # thin face edges so a big monochrome region reads as one coarse triangle, not a feature
    ax.add_collection(PolyCollection(cats["muted"][0], facecolors=cats["muted"][1], edgecolors="#ffffff",
                                     linewidths=0.15, zorder=1))
    ax.add_collection(PolyCollection(cats["solid"][0], facecolors=cats["solid"][1], edgecolors="#ffffff",
                                     linewidths=0.15, zorder=1))
    if cats["uncertain"][0]:  # unconfirmed feature-form -> hatched (BRIEF §0.5: show where we can't classify)
        ax.add_collection(PolyCollection(cats["uncertain"][0], facecolors=cats["uncertain"][1], edgecolors="#ffffff",
                                         linewidths=0.15, alpha=0.5, hatch="////", zorder=2))
    draw_isobaths(ax, fig, chart)
    draw_overlays(ax, chart)
    draw_points(ax, pts)
    draw_crenulations(ax, crens)
    draw_skeleton(ax, skel)

    ax.set_aspect("equal")
    ax.autoscale()
    if len(sys.argv) > 5:  # optional zoom: "xmin,xmax,ymin,ymax" in world metres
        xmin, xmax, ymin, ymax = (float(t) for t in sys.argv[5].split(","))
        ax.set_xlim(xmin, xmax)
        ax.set_ylim(ymin, ymax)
    ax.legend(handles=build_legend(counts, pts, crens), loc="upper right", fontsize=7, framealpha=0.93,
              title="geomorph: faces + pts + contour bends")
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
