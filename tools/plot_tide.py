#!/usr/bin/env python3
"""#309: one place at two water levels, with the tidal windows (plotting only).

Reads two output directories of `leadline route` run with --tide, at the low and at the high level, and the tide curve.
Faces, routes, windows and confidence are taken verbatim from the exports.
"""

import argparse
import csv
import datetime
import json

import matplotlib

matplotlib.use("Agg")
import matplotlib.dates as mdates  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import PolyCollection  # noqa: E402
from matplotlib.patches import Patch  # noqa: E402

from plot_routing import BANNER, FACE_STYLE, draw_faces, draw_route, draw_scale_bar, draw_source, read_chart, read_faces

INK = "#1f2933"
WATER = "#2a78d6"
BAND = "#a3312a"


def load(directory):
    with open(f"{directory}/route_summary.json", encoding="utf-8") as handle:
        summary = json.load(handle)
    with open(f"{directory}/tide_windows.json", encoding="utf-8") as handle:
        return summary, json.load(handle)


def read_water(path):
    """Faces without those the appraisal never entered: land and walls carry neither depth nor clearance."""
    with open(path, newline="", encoding="utf-8") as handle:
        dry = [not r["effective_depth_m"] or
               (float(r["effective_depth_m"]) == 0 and float(r["clearance_m"]) == 0)
               for r in csv.DictReader(handle)]
    return [f for f, d in zip(read_faces(path), dry) if not d]


def when(text):
    return datetime.datetime.strptime(text, "%Y-%m-%dT%H:%MZ")


def read_curve(path):
    rows = []
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            parts = line.split()
            if len(parts) == 2 and parts[0][:1].isdigit():
                rows.append((when(parts[0]), float(parts[1])))
    return rows


def frame(ax, box, title):
    ax.set_xlim(box[0], box[2])
    ax.set_ylim(box[1], box[3])
    ax.set_aspect("equal", adjustable="box")
    ax.set_xticks([])
    ax.set_yticks([])
    ax.set_title(title, fontsize=11, color=INK, loc="left")
    draw_scale_bar(ax, box[0], box[1], min(box[2] - box[0], box[3] - box[1]))


def draw_mode(ax, args, directory, summary, mode, scene):
    level = summary["params"]["water_level_m"]
    draw_faces(ax, read_water(f"{directory}/faces_{mode}.csv"), summary["params"]["low_confidence_cutoff"],
               mode == "advisory")
    draw_source(ax, scene)
    route = summary["modes"][mode]
    draw_route(ax, route)
    name = "Chart band" if mode == "raw" else "Leadline surface"
    verdict = "route, Caution" if route["found"] and route["caution_share"] > 0 else "route" if route["found"] else "NO ROUTE"
    frame(ax, args.box, f"{name}, water {level:+.2f} m\n{verdict}")


def draw_confidence(fig, ax, args, directory, scene, shallowest):
    faces = [f for f in read_water(f"{directory}/faces_advisory.csv") if f[7] > 0]
    polys = PolyCollection([[(f[0], f[1]), (f[2], f[3]), (f[4], f[5])] for f in faces], cmap="Blues", zorder=1)
    polys.set_array([f[6] for f in faces])
    polys.set_clim(0, 1)
    ax.add_collection(polys)
    draw_source(ax, scene)
    x, y, depth, conf = shallowest
    ax.plot(x, y, "o", mfc="none", mec=BAND, mew=2, ms=16, zorder=8)
    ax.annotate(f"the tide decides here:\n{depth:.2f} m at datum,\nconfidence {conf:.2f}", (x, y), (0.03, 0.72),
                textcoords="axes fraction", fontsize=9, color=INK, zorder=9,
                arrowprops=dict(arrowstyle="-", color=BAND), bbox=dict(facecolor="white", edgecolor="none", alpha=0.85))
    frame(ax, args.box, "Confidence of the surface\nwhere it is passable")
    fig.colorbar(polys, cax=ax.inset_axes([0.62, 0.06, 0.33, 0.015]), orientation="horizontal", ticks=[0, 0.5, 1])


def draw_tide(ax, args, tide):
    curve = read_curve(args.tide)
    end = curve[0][0] + datetime.timedelta(days=args.days)
    shown = [row for row in curve if row[0] <= end]
    surface = tide["modes"]["advisory"]["go_or_caution"]
    band = tide["modes"]["raw"]["go_or_caution"]
    for w in surface["windows"]:
        if when(w["open"]) < end:
            ax.axvspan(when(w["open"]), min(when(w["close"]), end), color="#3a9d8f", alpha=0.25, lw=0)
    ax.plot([r[0] for r in shown], [r[1] for r in shown], color=WATER, lw=2)
    for need, text, colour in ((band["level_needed_m"], "the chart band needs", BAND),
                               (surface["level_needed_m"], "the surface needs", "#1f6f64")):
        ax.axhline(need, color=colour, lw=1.4, ls="--")
        ax.text(shown[0][0], need + 0.06, f" {text} {need:+.2f} m", color=INK, fontsize=9, va="bottom",
                bbox=dict(facecolor="white", edgecolor="none", alpha=0.8, pad=1))
    ax.set_xlim(shown[0][0], end)
    ax.set_ylim(min(r[1] for r in shown) - 0.2, max(band["level_needed_m"], max(r[1] for r in shown)) + 0.5)
    ax.xaxis.set_major_formatter(mdates.DateFormatter("%d %b"))
    ax.set_ylabel(f"m above {tide['tide']['datum']}")
    ax.set_title(f"{tide['tide']['kind'].capitalize()} for {tide['tide']['station']} (UTC). Shaded: the surface has a route; "
                 f"the chart band has {len(band['windows'])} windows from {tide['tide']['from'][:10]} to {tide['tide']['to'][:10]}",
                 fontsize=10, color=INK, loc="left")
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--low", required=True)
    parser.add_argument("--high", required=True)
    parser.add_argument("--tide", required=True)
    parser.add_argument("--chart", required=True)
    parser.add_argument("--box", required=True, nargs=4, type=float, metavar=("X0", "Y0", "X1", "Y1"))
    parser.add_argument("--days", type=float, default=7)
    parser.add_argument("--place", required=True)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    scene = read_chart(args.chart)
    (low, tide), (high, _) = load(args.low), load(args.high)

    fig = plt.figure(figsize=(19, 12.5))
    grid = fig.add_gridspec(2, 4, height_ratios=[3.4, 1], left=0.035, right=0.98, top=0.86, bottom=0.05, hspace=0.12,
                            wspace=0.04)
    draw_mode(fig.add_subplot(grid[0, 0]), args, args.high, high, "raw", scene)
    draw_mode(fig.add_subplot(grid[0, 1]), args, args.low, low, "advisory", scene)
    draw_mode(fig.add_subplot(grid[0, 2]), args, args.high, high, "advisory", scene)
    draw_confidence(fig, fig.add_subplot(grid[0, 3]), args, args.high, scene,
                    tide["modes"]["advisory"]["go_or_caution"]["shallowest"])
    draw_tide(fig.add_subplot(grid[1, :]), args, tide)
    handles = [Patch(label=label, **{k: v for k, v in FACE_STYLE[key].items()})
               for key, label in (((0, False), "NoGo"), ((0, True), "NoGo, low confidence"), ((1, True), "Caution: enough water, low confidence"),
                                  ((2, False), "Go"))]
    fig.legend(handles=handles, loc="upper right", bbox_to_anchor=(0.98, 0.925), ncols=3, frameon=False, fontsize=10)
    p = low["params"]
    fig.text(0.5, 0.985, BANNER, ha="center", va="top", fontsize=12, fontweight="bold", color="#8b1a1a")
    fig.text(0.035, 0.945, f"{args.place}: draught {p['draft_m']:g} m, UKC margin {p['ukc_margin_m']:g} m",
             fontsize=14, color=INK, va="top")
    fig.text(0.035, 0.918, f"Chart datum {tide['chart_datum']}; tide {tide['tide']['kind']} above {tide['tide']['datum']}, NOAA CO-OPS",
             fontsize=10, color=INK, va="top")
    fig.savefig(args.out, dpi=110)
    print(f"plot_tide: wrote {args.out}")


if __name__ == "__main__":
    main()
