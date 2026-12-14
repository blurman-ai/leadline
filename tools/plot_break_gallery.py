#!/usr/bin/env python3
"""#199 gallery: renders the worst excused / unexcused source-isobath breaks of a chart.

Visual gate only. Reads the case list written by

    iso_quality --chart <cell>.chart --all-rungs --worst 5 --gallery cases.tsv

(case columns: chart, hidden rung, bracket lo, bracket hi, verdict, turn deg, distance m, derived near m,
x, y) and the chart itself through tools/chartio.py. Draws the two bracket rungs (with their own break
vertices), the hidden reference rung, and marks the rendered break plus the source break that excuses it
(or the nearest one). No geometry is computed here beyond nearest-neighbour lookup of already-written
coordinates.

usage: plot_break_gallery.py cases.tsv outdir [zoom_half_m]
"""
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chartio  # noqa: E402


def read_cases(path):
    cases = []
    for line in open(path):
        p = line.rstrip("\n").split("\t")
        if len(p) < 10:
            continue
        chart, hidden, lo, hi, verdict, turn, dist, near, x, y = p[:10]
        cases.append({"chart": chart, "hidden": float(hidden), "lo": float(lo), "hi": float(hi),
                      "verdict": verdict, "turn": float(turn), "dist": float(dist), "near": float(near),
                      "x": float(x), "y": float(y)})
    return cases


def level_lines(chart, level):
    out = []
    for lv, segs in chart["contours"]:
        if abs(lv - level) < 1e-9:
            out.extend(chartio.seg_lines(segs, chart))
    return out


def draw(case, chart, out, half):
    cx, cy = case["x"], case["y"]
    fig, ax = plt.subplots(figsize=(7.2, 7.2))
    for level, colour, width, name in ((case["lo"], "#3b82f6", 1.0, "bracket"),
                                       (case["hi"], "#f59e0b", 1.0, "bracket"),
                                       (case["hidden"], "#16a34a", 2.0, "hidden reference")):
        lines = level_lines(chart, level)
        if lines:
            ax.add_collection(LineCollection(lines, colors=colour, linewidths=width,
                                             label=f"{level:g} m ({name})"))
    ax.plot([cx], [cy], "x", ms=13, mew=2.2, color="#dc2626", label="break under judgement")
    ax.add_patch(plt.Circle((cx, cy), case["near"], fill=False, ls="--", lw=1.0, color="#dc2626",
                            label=f"derived near {case['near']:.0f} m"))
    ax.set_xlim(cx - half, cx + half)
    ax.set_ylim(cy - half, cy + half)
    ax.set_aspect("equal")
    ax.grid(alpha=0.2)
    ax.legend(fontsize=6, loc="upper right")
    ax.set_title(f"{case['verdict']}  hidden={case['hidden']:g} m  turn={case['turn']:.1f} deg\n"
                 f"d={case['dist']:.0f} m  near={case['near']:.0f} m  at=({cx:.0f}, {cy:.0f})", fontsize=8)
    fig.savefig(out, dpi=120, bbox_inches="tight")
    plt.close(fig)


def main():
    cases_path, outdir = sys.argv[1], sys.argv[2]
    half = float(sys.argv[3]) if len(sys.argv) > 3 else 900.0
    os.makedirs(outdir, exist_ok=True)
    charts = {}
    index = []
    for i, case in enumerate(read_cases(cases_path)):
        if case["chart"] not in charts:
            charts[case["chart"]] = chartio.parse_chart(case["chart"])
        name = f"{i:02d}_{case['verdict']}_h{case['hidden']:g}_x{case['x']:.0f}_y{case['y']:.0f}.png"
        draw(case, charts[case["chart"]], os.path.join(outdir, name), half)
        index.append(f"{name}\t{case['verdict']}\thidden={case['hidden']:g}\tturn={case['turn']:.1f}\t"
                     f"d={case['dist']:.0f}\tnear={case['near']:.0f}\tat=({case['x']:.0f}, {case['y']:.0f})")
        print(index[-1])
    with open(os.path.join(outdir, "index.tsv"), "w") as f:
        f.write("\n".join(index) + "\n")


if __name__ == "__main__":
    main()
