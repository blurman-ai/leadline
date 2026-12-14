#!/usr/bin/env python3
"""Render the #204 gates from C++ crossband_bench .plot files and the source .chart files.

Pure plotting (AGENTS.md): no geometry or surface computation here.
"""
import argparse
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

import plot_inverse201_gallery as g201


def render_panels(chart_path, levels, target_z, panels, out_png, suptitle, mark_pt=None):
    """2x2 grid; each panel carries its own world box so a zoomed panel can sit beside the crop."""
    xs = [b[0] for _, _, b in panels] + [b[2] for _, _, b in panels]
    ys = [b[1] for _, _, b in panels] + [b[3] for _, _, b in panels]
    union = (min(xs), min(ys), max(xs), max(ys))
    contours, soundings = g201.read_chart_features(chart_path, [lv for lv, _ in levels], union)
    fig, axes = plt.subplots(2, 2, figsize=(12.5, 11.5), constrained_layout=True)
    for ax, (plot_path, title, box) in zip(axes.flat, panels):
        g201.plot_panel(ax, contours, soundings, plot_path, box, title, levels, target_z, mark_pt=mark_pt)
    handles, labels = axes.flat[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=3, fontsize=8.5, frameon=True)
    fig.suptitle(suptitle, fontsize=11.5, fontweight="bold")
    os.makedirs(os.path.dirname(out_png), exist_ok=True)
    fig.savefig(out_png, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print("wrote", out_png)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data-dir", required=True)
    ap.add_argument("--work-dir", required=True)
    ap.add_argument("--out-dir", required=True)
    args = ap.parse_args()

    jp_chart = os.path.join(args.data_dir, "JP44MONC.chart")
    gr_chart = os.path.join(args.data_dir, "GR4APP12.chart")
    jp_box = (8136.15, 8839.27, 14136.15, 14839.27)
    jp_loops = (9300.0, 12050.0, 11100.0, 15000.0)
    gr_box = (26807.44, 32365.42, 34807.44, 40365.42)
    work = args.work_dir

    render_panels(
        jp_chart,
        [(5.0, "#38bdf8"), (20.0, "#1d4ed8")],
        10.0,
        [
            (os.path.join(work, "g204_jp_4096_0.plot"),
             "canonical, b=4096, needGain=0: 0 site insertions (segs=13, refMax=1181 m)", jp_box),
            (os.path.join(work, "g204_jp_16384_0.plot"),
             "canonical, b=16384, needGain=0: 0 site insertions (segs=13, refMax=1181 m)", jp_box),
            (os.path.join(work, "g204_jp_4096_10.plot"),
             "canonical, b=4096, needGain=10: 5 site insertions (segs=16, refMax=1181 m)", jp_box),
            (os.path.join(work, "g204_jp_16384_10.plot"),
             "canonical, b=16384, needGain=10: 8 site insertions (segs=15, refMax=814 m)", jp_box),
        ],
        os.path.join(args.out_dir, "jp44_starvation.png"),
        "Site 1 - JP44MONC hidden 10 m: scheduler budget starvation with profile ON (#204) [with answer]",
        mark_pt=(11136.15, 11839.27, "site sounding (11136, 11839)"),
    )

    render_panels(
        jp_chart,
        [(5.0, "#38bdf8"), (20.0, "#1d4ed8")],
        10.0,
        [
            (os.path.join(work, "g204_jp_t_off.plot"),
             "flat-sounding tension OFF: 2 rings, unexc=1 (57.5 deg), refMax=879 m", jp_box),
            (os.path.join(work, "g204_jp_t_on.plot"),
             "flat-sounding tension 100: 0 rings, unexc=0 (32.2 deg), refMax=624 m [wiggle FAIL]", jp_box),
            (os.path.join(work, "g204_jp_t_off.plot"),
             "zoom: rings at (10095, 12286) and (9820, 14060)", jp_loops),
            (os.path.join(work, "g204_jp_t_on.plot"),
             "zoom: both rings gone", jp_loops),
        ],
        os.path.join(args.out_dir, "jp44_fake_islands.png"),
        "Site 1 - JP44MONC hidden 10 m: biharmonic fake islands around pinned 10.00 m soundings (#204) [with answer]",
        mark_pt=(11136.15, 11839.27, "site sounding (11136, 11839)"),
    )

    render_panels(
        gr_chart,
        [(50.0, "#38bdf8"), (200.0, "#1d4ed8")],
        100.0,
        [
            (os.path.join(work, "g204_gr4_4096_0.plot"),
             "canonical, b=4096, needGain=0: bend starved (122 crop nodes, refMax=965 m)", gr_box),
            (os.path.join(work, "g204_gr4_4096_10.plot"),
             "canonical, b=4096, needGain=10: 169 crop nodes (refMax=527 m)", gr_box),
            (os.path.join(work, "g204_gr4_16384_10.plot"),
             "canonical, b=16384, needGain=10: 903 crop nodes (refMax=498 m)", gr_box),
            (os.path.join(work, "g204_gr4_tension.plot"),
             "tension default (pcg=5000), reaching reference: unexc=0, refMax=514 m [PASS]", gr_box),
        ],
        os.path.join(args.out_dir, "gr4_starvation.png"),
        "Site 2 - GR4APP12 hidden 100 m bend: scheduler need weighting vs the starved bend (#204) [with answer]",
        mark_pt=(29874.0, 37204.0, "195 spike (29874, 37204)"),
    )


if __name__ == "__main__":
    main()
