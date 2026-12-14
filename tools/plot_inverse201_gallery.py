#!/usr/bin/env python3
"""Render #201 inverse-reachability gallery from C++ crossband_bench .plot/.tsv and source .chart files.

Pure plotting only (AGENTS.md): no geometry or surface computation here.
"""
import argparse
import os
import sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection


def read_chart_features(chart_path, levels_keep, box):
    x0, y0, x1, y1 = box
    contours = {lv: [] for lv in levels_keep}
    soundings = []
    sx = sy = 1.0
    ox = oy = 0.0
    mode = None
    rem = 0
    cur_lv = None
    with open(chart_path) as f:
        for line in f:
            p = line.split()
            if not p or p[0] == "#":
                continue
            if p[0] == "META":
                sx, sy, ox, oy = float(p[1]), float(p[2]), float(p[3]), float(p[4])
            elif p[0] == "CONTOUR":
                cur_lv = float(p[1])
                rem = int(p[2])
                mode = "C" if cur_lv in contours else "SKIP"
            elif p[0] == "SOUNDING":
                rem = int(p[1])
                mode = "S"
            elif rem > 0:
                rem -= 1
                if mode == "C":
                    ax, ay = float(p[0]) / sx + ox, float(p[1]) / sy + oy
                    bx, by = float(p[2]) / sx + ox, float(p[3]) / sy + oy
                    if (x0 <= ax <= x1 and y0 <= ay <= y1) or (x0 <= bx <= x1 and y0 <= by <= y1):
                        contours[cur_lv].append([(ax, ay), (bx, by)])
                elif mode == "S":
                    x, y, z = float(p[0]) / sx + ox, float(p[1]) / sy + oy, float(p[2])
                    if x0 <= x <= x1 and y0 <= y <= y1:
                        soundings.append((x, y, z))
            else:
                mode = None
    return contours, soundings


def read_plot_groups(plot_path):
    groups = {"REF": [], "RECON": []}
    with open(plot_path) as f:
        for line in f:
            if not line.startswith("PLAN "):
                continue
            p = line.split()
            if len(p) >= 6 and p[1] in groups:
                groups[p[1]].append([(float(p[2]), float(p[3])), (float(p[4]), float(p[5]))])
    return groups


def plot_panel(ax, contours, soundings, plot_path, box, title, level_colors, target_z, mark_pt=None):
    x0, y0, x1, y1 = box
    for lv, color in level_colors:
        segs = contours.get(lv, [])
        if segs:
            ax.add_collection(LineCollection(segs, colors=color, linewidths=0.9, alpha=0.7, label=f"source {lv:g} m"))
    if soundings:
        xs = [s[0] for s in soundings]
        ys = [s[1] for s in soundings]
        ax.scatter(xs, ys, s=8, c="#666666", alpha=0.55, zorder=3)
        eq = [s for s in soundings if abs(s[2] - target_z) < 0.05]
        if eq:
            ax.scatter([s[0] for s in eq], [s[1] for s in eq], s=28, facecolors="none",
                       edgecolors="#d97706", linewidths=1.3, zorder=5, label=f"SOUNDG z={target_z:g} m")
    groups = read_plot_groups(plot_path)
    if groups["REF"]:
        ax.add_collection(LineCollection(groups["REF"], colors="#111111", linewidths=1.5,
                                         linestyles="--", zorder=4, label=f"hidden REF {target_z:g} m"))
    if groups["RECON"]:
        ax.add_collection(LineCollection(groups["RECON"], colors="#dc2626", linewidths=1.6,
                                         zorder=6, label=f"RECON {target_z:g} m"))
    if mark_pt is not None:
        ax.scatter([mark_pt[0]], [mark_pt[1]], s=65, marker="x", c="#7c3aed", linewidths=1.8, zorder=7, label=mark_pt[2])
    ax.set_xlim(x0, x1)
    ax.set_ylim(y0, y1)
    ax.set_aspect("equal")
    ax.set_title(title, fontsize=9.5)
    ax.tick_params(labelsize=7.5)
    ax.grid(True, alpha=0.2)


def render_grid(chart_path, levels, box, target_z, panels, out_png, suptitle, mark_pt=None):
    contours, soundings = read_chart_features(chart_path, [lv for lv, _ in levels], box)
    fig, axes = plt.subplots(2, 2, figsize=(12.5, 11.5), constrained_layout=True)
    for ax, (plot_path, title) in zip(axes.flat, panels):
        plot_panel(ax, contours, soundings, plot_path, box, title, levels, target_z, mark_pt=mark_pt)
    handles, labels = axes.flat[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=3, fontsize=8.5, frameon=True)
    fig.suptitle(suptitle, fontsize=11.5, fontweight="bold")
    os.makedirs(os.path.dirname(out_png), exist_ok=True)
    fig.savefig(out_png, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print("wrote", out_png)


def render_section(sec_dir, out_png):
    series = [
        ("sec_naive_full.tsv", "Full chart (true 100 m)", "#111111", "--", 1.8),
        ("sec_naive_hold.tsv", "naive (spike at 29874)", "#6b7280", ":", 1.5),
        ("sec_c_lr_tip32_hold.tsv", "#200 local-relax (r=1000, s=32)", "#d97706", "-", 1.7),
        ("sec_c_g_tip32_hold.tsv", "canonical global (b=32768, no-prof)", "#2563eb", "-", 1.6),
        ("sec_t_base_hold.tsv", "tension default (pcg=5000)", "#dc2626", "-", 1.8),
    ]
    fig, ax = plt.subplots(figsize=(10.0, 4.6), constrained_layout=True)
    for fn, label, color, ls, lw in series:
        path = os.path.join(sec_dir, fn)
        if not os.path.exists(path):
            continue
        xs, zs = [], []
        with open(path) as f:
            f.readline()
            for line in f:
                c = line.strip().split("\t")
                if len(c) >= 4:
                    xs.append(float(c[1]))
                    zs.append(float(c[3]))
        ax.plot(xs, zs, label=label, color=color, linestyle=ls, linewidth=lw)
    ax.axhline(100.0, color="#059669", linestyle="-.", linewidth=1.1, label="hidden level 100 m")
    ax.axvline(29874.0, color="#7c3aed", linestyle=":", linewidth=1.0, label="spike x=29874")
    ax.invert_yaxis()
    ax.set_xlabel("world x (m) along y = 37209 m")
    ax.set_ylabel("depth (m, positive down)")
    ax.set_title("GR4APP12 1D section (29500, 37209) -> (31800, 37209) [with answer]: why #200 1/d local-relax shifts shallow")
    ax.grid(True, alpha=0.25)
    ax.legend(fontsize=8.5, loc="lower left")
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

    jp_best = os.path.join(args.work_dir, "jp44_h3", "t_ms100_ts10_p15.plot")
    if not os.path.exists(jp_best):
        jp_best = os.path.join(args.work_dir, "jp44_h3", "t_ms60_ts10.plot")

    render_grid(
        jp_chart,
        [(5.0, "#38bdf8"), (20.0, "#1d4ed8")],
        (8136.15, 8839.27, 14136.15, 14839.27),
        10.0,
        [
            (os.path.join(args.work_dir, "base", "jp44_naive.plot"),
             "naive / canonical(4096): unexc50=3 (180°), refMax=1181 m [FAIL]"),
            (os.path.join(args.work_dir, "jp44_h1", "c_lr_b32_noprof_r1000_s32.plot"),
             "#200 local-relax (b=32768, no-prof, r=1000, s=32): unexc50=6, refMax=796 m [FAIL]"),
            (os.path.join(args.work_dir, "jp44_h1", "t_def_p5000.plot"),
             "tension default (maxSpacing=350 m, pcg=5000): unexc50=5 (116°), refMax=601 m [FAIL]"),
            (jp_best,
             "tension (maxSpacing=100 m, ts=10, p=1.5): unexc50=1 (57.5°), refMax=611 m [PASS]"),
        ],
        os.path.join(args.out_dir, "jp44_reachability.png"),
        "Site 1 — JP44MONC hidden 10 m around (11136.15, 11839.27) [with answer]",
        mark_pt=(11136.15, 11839.27, "site sounding (11136, 11839)"),
    )

    gr_best = os.path.join(args.work_dir, "gr4_h4", "t_hinge_an3.plot")
    if not os.path.exists(gr_best):
        gr_best = os.path.join(args.work_dir, "gr4_h4", "t_an3.plot")

    render_grid(
        gr_chart,
        [(50.0, "#38bdf8"), (200.0, "#1d4ed8")],
        (26807.44, 32365.42, 34807.44, 40365.42),
        100.0,
        [
            (os.path.join(args.work_dir, "base", "gr4_naive.plot"),
             "naive: unexc50=13 (132°), refMax=965 m [FAIL]"),
            (os.path.join(args.work_dir, "gr4_h2", "c_lr_tip32_r1000_s32.plot"),
             "#200 local-relax (b=32768, no-prof, r=1000, s=32): unexc50=17, refMax=1021 m [FAIL]"),
            (os.path.join(args.work_dir, "gr4_h4", "t_base.plot"),
             "tension default (pcg=5000): unexc50=0 (48.3°), refMax=514 m [PASS]"),
            (gr_best,
             "tension + kink-hinges + aniso=3 (pcg=5000): unexc50=0 (43.2°), refMax=356 m [PASS]"),
        ],
        os.path.join(args.out_dir, "gr4_reachability.png"),
        "Site 2 — GR4APP12 hidden 100 m bend (spike at 29874, 37204) [with answer]",
        mark_pt=(29874.0, 37204.0, "195 spike (29874, 37204)"),
    )

    render_section(os.path.join(args.work_dir, "gr4_h4"), os.path.join(args.out_dir, "gr4_section_trace.png"))


if __name__ == "__main__":
    main()
