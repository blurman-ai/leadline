#!/usr/bin/env python3
"""Stage-4 closure headline figure (#172): four panels per case —
source chart | naive P1 isobaths | product isobaths + confidence hatching | truth isobaths —
with one cross-section strip under each panel. Pure plotting over the rows exported by
the C++ headline_stage4 tool; no geometry logic here.

Usage: plot_headline_stage4.py --case LABEL=ROWS [--case ...] --out OUT.png
"""
from __future__ import annotations

import argparse
import math

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

LOW_CONFIDENCE = 1 / 3  # kBoundedConfidence: the assumed class ends here (#257)

PANELS = [
    ("SRC", "source chart", "#444444"),
    ("NAIVE", "naive P1 isobaths", "#d95f0e"),
    ("PRODUCT", "product isobaths + confidence", "#08589e"),
    ("TRUTH", "truth isobaths", "#1a9850"),
]


def parse_rows(path):
    meta = {}
    stats = {}
    plan = {"SRC": [], "NAIVE": [], "PRODUCT": [], "TRUTH": [], "TRUTHCHART": [], "DEPARE": [], "LAND": [], "WALL": []}
    soundings = []
    profiles = []
    grid = []
    for line in open(path, encoding="utf-8"):
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "META":
            for token in parts[1:]:
                key, _, value = token.partition("=")
                try:
                    meta[key] = float(value)
                except ValueError:
                    meta[key] = value
        elif parts[0] == "STATS":
            try:
                stats[parts[1]] = float(parts[2])
            except (IndexError, ValueError):
                pass
        elif parts[0] == "PLAN" and len(parts) >= 6:
            tag = parts[1]
            # Soundings carry 6 fields (no second endpoint), so they are matched before the segment shape.
            if tag == "SND":
                soundings.append((float(parts[2]), float(parts[3]), float(parts[4]), int(float(parts[5]))))
            elif tag in plan and len(parts) >= 7:
                seg = ((float(parts[3]), float(parts[4])), (float(parts[5]), float(parts[6])))
                extra = [float(v) for v in parts[7:]]
                plan[tag].append((seg, float(parts[2]), extra))
        elif parts[0] == "GRID" and len(parts) >= 7:
            grid.append(tuple(float(v) for v in parts[1:7]))
        elif parts[0] == "PROFILE" and len(parts) >= 8:
            profiles.append(tuple(float(v) for v in parts[1:8]))
    return {"meta": meta, "stats": stats, "plan": plan, "soundings": soundings, "profiles": profiles,
            "grid": grid}


def add_segments(ax, entries, color, width, style="-", zorder=2, alpha=1.0, split_confidence=False):
    if not entries:
        return
    if split_confidence:
        high = [(e[0], e[1]) for e in entries if not e[2] or e[2][0] >= LOW_CONFIDENCE]
        low = [(e[0], e[1]) for e in entries if e[2] and e[2][0] < LOW_CONFIDENCE]
        if high:
            ax.add_collection(LineCollection([s for s, _ in high], colors=color, linewidths=width,
                                             linestyles="-", zorder=zorder, alpha=alpha))
        if low:
            # Low-confidence segments: dashed and faint — the hatching language of BRIEF 0.5.
            ax.add_collection(LineCollection([s for s, _ in low], colors=color, linewidths=width,
                                             linestyles=(0, (2, 1.4)), zorder=zorder, alpha=0.55))
            ax.add_collection(LineCollection([s for s, _ in low], colors=color, linewidths=width + 1.6,
                                             linestyles=(0, (0.35, 2.6)), zorder=zorder - 0.1, alpha=0.8))
    else:
        ax.add_collection(LineCollection([e[0] for e in entries], colors=color, linewidths=width,
                                         linestyles=style, zorder=zorder, alpha=alpha))


def window_of(meta):
    return meta["x0"], meta["x1"], meta["y0"], meta["y1"]


def draw_plan(ax, row, panel):
    meta = row["meta"]
    tag, title, color = panel
    x0, x1, y0, y1 = window_of(meta)
    ax.set_facecolor("#f7fbff")
    add_segments(ax, row["plan"]["DEPARE"], "#9ecae1", 0.5, style=(0, (1, 1.6)), zorder=1, alpha=0.7)
    add_segments(ax, row["plan"]["LAND"], "#7a7a7a", 1.0, zorder=2)
    add_segments(ax, row["plan"]["WALL"], "#252525", 1.6, zorder=3)
    if tag == "SRC":
        add_segments(ax, row["plan"]["SRC"], color, 1.3, zorder=4)
        if row["soundings"]:
            snd = [s for s in row["soundings"]]
            ax.scatter([s[0] for s in snd], [s[1] for s in snd], s=4, color="#222222", alpha=0.6, zorder=5)
    elif tag == "NAIVE":
        add_segments(ax, row["plan"]["NAIVE"], color, 1.2, zorder=4)
        add_segments(ax, row["plan"]["SRC"], "#bbbbbb", 0.7, zorder=3, alpha=0.8)
    elif tag == "PRODUCT":
        add_segments(ax, row["plan"]["PRODUCT"], color, 1.2, zorder=4, split_confidence=True)
        add_segments(ax, row["plan"]["SRC"], "#bbbbbb", 0.7, zorder=3, alpha=0.8)
    else:
        add_segments(ax, row["plan"]["TRUTH"], color, 1.3, zorder=4)
        add_segments(ax, row["plan"]["TRUTHCHART"], color, 0.9, style=(0, (4, 2)), zorder=3, alpha=0.45)
    ax.plot([meta["sx1"], meta["sx2"]], [meta["sy1"], meta["sy2"]], color="#e7298a", lw=1.0, ls=":", zorder=6)
    ax.set_xlim(x0, x1)
    ax.set_ylim(y0, y1)
    ax.set_aspect("equal", adjustable="box")
    ax.set_xticks([])
    ax.set_yticks([])


def series_by_key(profiles, idx):
    out = [(p[0], p[idx]) for p in profiles if math.isfinite(p[idx])]
    if not out:
        return [], []
    return [v[0] for v in out], [v[1] for v in out]


def draw_strip(ax, row, panel, case_index):
    profiles = row["profiles"]
    if not profiles:
        ax.axis("off")
        return
    tag = panel[0]
    st, sv = series_by_key(profiles, 5)  # truth
    nt, nv = series_by_key(profiles, 3)  # naive
    pt, pv = series_by_key(profiles, 4)  # product
    if tag == "TRUTH":
        if st:
            ax.plot(st, sv, color="#1a9850", lw=1.6)
    elif tag == "NAIVE":
        if st:
            ax.plot(st, sv, color="#1a9850", lw=1.0, alpha=0.6)
        if nt:
            ax.plot(nt, nv, color="#d95f0e", lw=1.5)
    elif tag == "PRODUCT":
        if st:
            ax.plot(st, sv, color="#1a9850", lw=1.0, alpha=0.6)
        if pt:
            ax.plot(pt, pv, color="#08589e", lw=1.5)
        conf = [(p[0], p[6]) for p in profiles if math.isfinite(p[6]) and math.isfinite(p[4])]
        if conf:
            ax2 = ax.twinx()
            ax2.fill_between([c[0] for c in conf], [c[1] for c in conf], 1.0, color="#08589e", alpha=0.12)
            ax2.axhline(LOW_CONFIDENCE, color="#08589e", lw=0.5, ls=":", alpha=0.5)
            ax2.set_ylim(0.0, 1.02)
            ax2.set_yticks([])
    else:  # SRC: what the source chart knows along the line — charted levels as horizontal guides.
        levels = sorted({round(e[1], 6) for e in row["plan"]["SRC"]})
        if st:
            ax.plot(st, sv, color="#1a9850", lw=1.0, alpha=0.45)
        for level in levels:
            ax.axhline(level, color="#444444", lw=0.7, alpha=0.75)
    ax.invert_yaxis()
    ax.tick_params(labelsize=5, length=1.5)
    ax.grid(True, ls=":", alpha=0.3)
    for spine in ("top", "right"):
        ax.spines[spine].set_visible(False)


def caption_numbers():
    # #170 post-#196 typed-corpus hold-out gate (backlog/glm/tension_gate/REPORT.md), the evidence
    # that promoted `tension` as the product default on 2026-12-14. Quoted verbatim; the tune-split
    # guard regression on US3EC08M__US5BALAD is in the report and is not part of the hold-out rule.
    return ("#170 hold-out gate, post-#196 typed corpus (12 pairs / 7 coarse charts), tension #159 defaults:\n"
            "shape geomean 0.9207 CI [0.8347, 0.9876] (6 better / 1 worse, 0 charts > +5%), "
            "guard geomean 0.9643, guard worst 1.0022, rule=MET — promoted 2026-12-14\n"
            "dashed + hatched = product segment of the assumed class")


def grid_fields(row):
    """(xs, ys, diff_naive, diff_product, conf) as square masked arrays over the audit grid."""
    g = row["grid"]
    if not g:
        return None
    n = int(round(math.sqrt(len(g))))
    if n * n != len(g):
        return None
    xs = np.array([v[0] for v in g]).reshape(n, n)
    ys = np.array([v[1] for v in g]).reshape(n, n)
    zn = np.array([v[2] for v in g]).reshape(n, n)
    zp = np.array([v[3] for v in g]).reshape(n, n)
    zt = np.array([v[4] for v in g]).reshape(n, n)
    conf = np.array([v[5] for v in g]).reshape(n, n)
    return xs, ys, np.ma.masked_invalid(zn - zt), np.ma.masked_invalid(zp - zt), np.ma.masked_invalid(conf)


def draw_diag_case(fig, row, row_index, rows):
    """Three maps that answer 'where is the surface wrong' without the reader knowing the seabed."""
    fields = grid_fields(row)
    if fields is None:
        return
    xs, ys, dn, dp, conf = fields
    lim = float(np.nanpercentile(np.abs(np.concatenate([np.ma.compressed(dn), np.ma.compressed(dp)])), 95)) or 1.0
    maps = [
        (dn, f"naive P1 - truth (m)", "coolwarm", -lim, lim),
        (dp, f"product ({row['meta'].get('surface', 'product')}) - truth (m)", "coolwarm", -lim, lim),
        (conf, "product confidence", "Blues_r", 0.0, 1.0),
    ]
    for k, (field, title, cmap, vmin, vmax) in enumerate(maps):
        ax = fig.add_subplot(rows, 3, row_index * 3 + k + 1)
        mesh = ax.pcolormesh(xs, ys, field, cmap=cmap, vmin=vmin, vmax=vmax, shading="auto", rasterized=True)
        if k == 2:
            cs = ax.contour(xs, ys, field, levels=[LOW_CONFIDENCE], colors="#08306b", linewidths=0.7)
            ax.clabel(cs, fmt={LOW_CONFIDENCE: "assumed"}, fontsize=6)
        add_segments(ax, row["plan"]["SRC"], "#222222", 0.5, zorder=3, alpha=0.6)
        add_segments(ax, row["plan"]["WALL"], "#000000", 0.9, zorder=4)
        add_segments(ax, row["plan"]["LAND"], "#666666", 0.8, zorder=4)
        ax.set_xlim(row["meta"]["x0"], row["meta"]["x1"])
        ax.set_ylim(row["meta"]["y0"], row["meta"]["y1"])
        ax.set_aspect("equal", adjustable="box")
        ax.set_xticks([])
        ax.set_yticks([])
        ax.set_title(title, fontsize=9.5)
        if k == 0:
            ax.set_ylabel(row["label"], fontsize=9)
        fig.colorbar(mesh, ax=ax, fraction=0.04, pad=0.02).ax.tick_params(labelsize=6)


def write_diag(cases, out):
    """Companion diagnostic image: difference-vs-truth maps and the confidence field, same windows."""
    n = len(cases)
    fig = plt.figure(figsize=(13.5, 4.6 * n + 1.0), dpi=120)
    for i, row in enumerate(cases):
        draw_diag_case(fig, row, i, n)
    fig.suptitle("Stage-4 headline diagnostics - where the reconstruction differs from truth, and whether "
                 "the confidence field admits it\n"
                 "coolwarm = signed depth error (blue shallower, red deeper), clipped at the 95th percentile; "
                 "confidence: dark line = limit of the assumed class (hatched)", fontsize=10)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    fig.savefig(out)
    print(f"wrote {out}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", action="append", required=True, help="LABEL=rows-path, one per scene (max 3)")
    parser.add_argument("--out")
    parser.add_argument("--diag-out", default="",
                        help="optional companion diagnostic image: naive-truth, product-truth and confidence maps")
    parser.add_argument("--subtitle", default="")
    parser.add_argument("--crop-m", default="0",
                        help="display-only crop per case, comma list aligned with --case order "
                             "(0 = full exported frame); square of this size centred on median exported sounding")
    parser.add_argument("--level-step", default="1",
                        help="display-only isobath thinning per case, comma list aligned with --case order")
    args = parser.parse_args()
    crops = [float(v) for v in args.crop_m.split(",")]
    steps = [int(v) for v in args.level_step.split(",")]
    cases = []
    for case_index, spec in enumerate(args.case):
        label, _, path = spec.partition("=")
        row = parse_rows(path)
        row["label"] = label
        crop_m = crops[case_index] if case_index < len(crops) else crops[-1]
        level_step = steps[case_index] if case_index < len(steps) else steps[-1]
        if level_step > 1:
            for tag in ("NAIVE", "PRODUCT", "TRUTH", "TRUTHCHART", "SRC"):
                levels = sorted({e[1] for e in row["plan"][tag]})
                keep = {lv for i, lv in enumerate(levels) if i % level_step == 0}
                row["plan"][tag] = [e for e in row["plan"][tag] if e[1] in keep]
        if crop_m > 0.0:
            snd = row["soundings"]
            if snd:
                xs = sorted(s[0] for s in snd)
                ys = sorted(s[1] for s in snd)
                cx, cy = xs[len(xs) // 2], ys[len(ys) // 2]
            else:
                cx = 0.5 * (row["meta"]["x0"] + row["meta"]["x1"])
                cy = 0.5 * (row["meta"]["y0"] + row["meta"]["y1"])
            half = 0.5 * crop_m
            x0, x1 = cx - half, cx + half
            y0, y1 = cy - half, cy + half
            # stay inside the exported frame so the crop never shows unsampled space
            x0 = max(x0, row["meta"]["x0"])
            y0 = max(y0, row["meta"]["y0"])
            x1 = min(x1, row["meta"]["x1"])
            y1 = min(y1, row["meta"]["y1"])
            row["meta"]["x0"], row["meta"]["x1"], row["meta"]["y0"], row["meta"]["y1"] = x0, x1, y0, y1
        cases.append(row)

    if args.diag_out:
        write_diag(cases, args.diag_out)
    if not args.out:
        return 0
    n = len(cases)
    fig = plt.figure(figsize=(17.5, 5.1 * n + 1.6), dpi=120)
    height_ratios = []
    for _ in cases:
        height_ratios.extend([3.0, 0.85])
    gs = fig.add_gridspec(2 * n, 4, height_ratios=height_ratios, hspace=0.32, wspace=0.08)

    for i, row in enumerate(cases):
        method = str(row["meta"].get("surface", "product"))
        for j, panel in enumerate(PANELS):
            ax = fig.add_subplot(gs[2 * i, j])
            draw_plan(ax, row, panel)
            if i == 0:
                ax.set_title(f"product ({method}) isobaths + confidence" if panel[0] == "PRODUCT" else panel[1],
                             fontsize=11)
            ax.set_ylabel(row["label"], fontsize=9) if j == 0 else None
            sx = fig.add_subplot(gs[2 * i + 1, j])
            draw_strip(sx, row, panel, i)

    method = str(cases[0]["meta"].get("surface", "product"))
    legend = [
        plt.Line2D([], [], color="#1a9850", lw=1.4, label="truth"),
        plt.Line2D([], [], color="#08589e", lw=1.4, label=f"product ({method})"),
        plt.Line2D([], [], color="#08589e", lw=1.4, ls=(0, (2, 1.4)), alpha=0.6, label="product, assumed (hatched)"),
        plt.Line2D([], [], color="#d95f0e", lw=1.4, label="naive P1"),
        plt.Line2D([], [], color="#444444", lw=1.2, label="charted contour"),
        plt.Line2D([], [], color="#e7298a", lw=1.0, ls=":", label="cross-section line"),
    ]
    fig.legend(handles=legend, loc="lower center", ncol=3, fontsize=8.5, frameon=False)
    title = "Stage-4 headline — advisory reconstruction, NOT navigational depth"
    if args.subtitle:
        title += "\n" + args.subtitle
    fig.suptitle(title + "\n" + caption_numbers(), fontsize=11.5)
    fig.tight_layout(rect=(0, 0.035, 1, 0.955))
    fig.savefig(args.out)
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
