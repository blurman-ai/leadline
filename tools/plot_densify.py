#!/usr/bin/env python3
"""082 gate — densify before/after: uniform (no cap, fixed step) vs density-adaptive + depth-cap.

Plotting only — reads exported .iso files, draws. Shows that depth-cap removes deep
synthetic isobaths and that density-adaptive thins synthetics where source data is sparse
(far from shore / large TIN faces). Colour = depth level.

Three panels share one colour scale:
  1. SOURCE      — the chart's source contours (immutable skeleton).
  2. UNIFORM      — fixed-step densify, no cap (the naive baseline).
  3. ADAPTIVE+CAP — density-adaptive step + depth-cap (this task).

Usage: plot_densify.py <chart> <uniform.iso> <adaptive.iso> <out.png> [cap_m] [title]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.cm import ScalarMappable  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402
from matplotlib.colors import Normalize  # noqa: E402

from chartio import parse_chart, seg_lines  # noqa: E402
from render_stage3 import read_iso  # noqa: E402


def draw_iso(ax, iso, cmap, norm, lw):
    for lv, segs in iso:
        ax.add_collection(LineCollection(segs, colors=[cmap(norm(lv))], linewidths=lw, zorder=2))


def nseg(iso):
    return sum(len(s) for _, s in iso)


def main():
    chart_p, uni_p, adp_p, out = sys.argv[1:5]
    cap = float(sys.argv[5]) if len(sys.argv) > 5 else 50.0
    title = sys.argv[6] if len(sys.argv) > 6 else "082 — density-aware densify + depth-cap"

    chart = parse_chart(chart_p)
    uni = read_iso(uni_p)
    adp = read_iso(adp_p)
    all_levels = [lv for lv, _ in uni] + [lv for lv, _ in adp]
    norm = Normalize(vmin=min(all_levels), vmax=max(all_levels))
    cmap = plt.get_cmap("viridis")

    fig, ax = plt.subplots(1, 3, figsize=(20, 7.5))

    for lv, segs in chart["contours"]:
        ax[0].add_collection(LineCollection(seg_lines(segs, chart), colors="#7aa6c2", linewidths=1.0))
    ax[0].set_title(f"SOURCE — {len(chart['contours'])} chart contours")

    draw_iso(ax[1], uni, cmap, norm, 0.5)
    ax[1].set_title(f"UNIFORM (no cap) — {len(uni)} levels, {nseg(uni)} segs")

    draw_iso(ax[2], adp, cmap, norm, 0.5)
    ax[2].set_title(f"ADAPTIVE + cap {cap:.0f} m — {len(adp)} levels, {nseg(adp)} segs")

    for a in ax:
        a.set_aspect("equal")
        a.autoscale_view()
        a.set_xlabel("x, m")
    ax[0].set_ylabel("y, m")
    fig.colorbar(ScalarMappable(norm=norm, cmap=cmap), ax=ax[2], label="depth, m", shrink=0.8)
    fig.suptitle(f"{title} — advisory reconstruction, NOT navigational depth", fontsize=13)
    fig.savefig(out, dpi=120, bbox_inches="tight")
    print(f"wrote {out}: uniform {nseg(uni)} segs / adaptive {nseg(adp)} segs "
          f"({100 * (1 - nseg(adp) / max(1, nseg(uni))):.0f}% fewer)")


if __name__ == "__main__":
    main()
