#!/usr/bin/env python3
"""Plan-view comparison of two `crossband_bench --holdout-plot` exports. Plot only.

Reads the deterministic rows the bench already wrote (PLAN REF / PLAN RECON / PLAN SND) and draws them
side by side over the same fixed crop, so the #200 question — does the loop-relaxed surface put the
hidden isobath somewhere else at this site — is answered by the image, not by re-deriving geometry here.

Usage: plot_loop_relax_gate.py A.plot B.plot out.png
       [--win x0 y0 x1 y1] [--centre x y] [--title TEXT]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.lines import Line2D

INK, TEAL, DARK, RED = "#122f44", "#008573", "#63768b", "#b6381f"


def read_rows(path):
    rows = {"META": {}, "REF": [], "RECON": [], "SND": []}
    for line in open(path):
        t = line.split()
        if not t:
            continue
        if t[0] == "META":
            rows["META"] = dict(kv.split("=", 1) for kv in t[1:] if "=" in kv)
            continue
        if t[0] != "PLAN":
            continue
        kind = t[1]
        if kind in ("REF", "RECON") and len(t) >= 6:
            x, y, a, b = map(float, t[2:6])
            rows[kind].append(((x, y), (a, b)))
        elif kind == "SND" and len(t) >= 6:
            rows["SND"].append((float(t[2]), float(t[3]), float(t[4])))
    return rows


def panel(ax, rows, title, win, centre):
    for kind, colour, width, style in (("REF", DARK, 1.8, "--"), ("RECON", TEAL, 2.6, "-")):
        ax.add_collection(LineCollection([s for s in rows[kind] if inside(s, win)], color=colour, lw=width,
                                         linestyle=style, zorder=3))
    near = [s for s in rows["SND"] if inside(((s[0], s[1]), (s[0], s[1])), win)]
    ax.scatter([s[0] for s in near], [s[1] for s in near], s=16, color=INK, zorder=5)
    ax.scatter([centre[0]], [centre[1]], s=80, marker="x", lw=2.5, color=RED, zorder=7)
    ax.set(xlim=(win[0], win[2]), ylim=(win[1], win[3]), aspect="equal", facecolor="#f7fafb")
    ax.grid(color="#dfe8eb", linewidth=0.55)
    for edge in ax.spines.values():
        edge.set_color("#e1e9ed")
    ax.tick_params(colors=DARK, labelsize=8, length=0, pad=5)
    ax.set_title(title, loc="left", fontsize=12, weight="bold", color=INK, pad=10)


def mean_title(title, rows):
    mean = rows["META"].get("recon_mean")
    return title if mean is None else f"{title}  ·  recon mean {float(mean):.1f} m"


def inside(seg, win):
    (ax, ay), (bx, by) = seg
    lo_x, hi_x = min(ax, bx), max(ax, bx)
    lo_y, hi_y = min(ay, by), max(ay, by)
    return hi_x >= win[0] and lo_x <= win[2] and hi_y >= win[1] and lo_y <= win[3]


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    left, right, out = sys.argv[1:4]
    centre = (11239.92, 11741.07)  # fixed reference sample of the #200 ticket
    if "--centre" in sys.argv:
        i = sys.argv.index("--centre")
        centre = (float(sys.argv[i + 1]), float(sys.argv[i + 2]))
    win = (centre[0] - 1250.0, centre[1] - 1250.0, centre[0] + 1250.0, centre[1] + 1250.0)
    headline = "JP44MONC: both surfaces miss the held-out 10 m contour at the reference sample"
    if "--title" in sys.argv:
        headline = sys.argv[sys.argv.index("--title") + 1]
    if "--win" in sys.argv:
        i = sys.argv.index("--win")
        win = tuple(map(float, sys.argv[i + 1:i + 5]))
    a, b = read_rows(left), read_rows(right)
    fig, axes = plt.subplots(1, 2, figsize=(13.0, 7.0), sharey=True)
    fig.subplots_adjust(left=0.055, right=0.985, top=0.80, bottom=0.16, wspace=0.06)
    fig.text(0.055, 0.935, headline, fontsize=17, weight="bold", color=INK)
    fig.text(0.055, 0.885,
             "JP44MONC / hidden 10 m rung held out / identical crop in metres / "
             "global tension solve vs #200 local relaxation in the insertion loop",
             fontsize=10, color=DARK)
    panel(axes[0], a, mean_title("Global solve after the budget", a), win, centre)
    panel(axes[1], b, mean_title("Local relaxation in the loop", b), win, centre)
    handles = [
        Line2D([], [], color=DARK, ls="--", lw=1.8, label="Hidden contour (held out)"),
        Line2D([], [], color=TEAL, lw=2.6, label="TIN reconstruction"),
        Line2D([], [], color=INK, marker="o", ls="", ms=5, label="Chart sounding"),
        Line2D([], [], color=RED, marker="x", ls="", ms=8, label="Crop centre sample"),
    ]
    fig.legend(handles=handles, loc="lower center", ncol=4, bbox_to_anchor=(0.5, 0.045), frameon=False, labelcolor=INK)
    fig.text(0.5, 0.012,
             "Diagnostic only. Advisory reconstruction, no independent seabed truth, never for navigation.",
             ha="center", color=DARK, fontsize=9)
    fig.savefig(out, dpi=125)
    return 0


if __name__ == "__main__":
    sys.exit(main())
