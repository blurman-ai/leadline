#!/usr/bin/env python3
"""Render #191 hidden-rung plan crops and vertical sections from crossband_bench plot rows.

Adapted from backlog/glm/tension_gate/render_gate_crops.py for the six-variant control corpus.
Pure plotting over the bench's exported PLAN/PROFILE rows. No pipeline geometry logic.
"""
from __future__ import annotations

import argparse
import gzip
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

VARIANTS = ["naive", "canonicalres", "canonicaltopores", "canonicaltopo", "canonical", "tension"]
COLORS = {
    "naive": "#f46d43",
    "canonicalres": "#9e9ac8",
    "canonicaltopores": "#969696",
    "canonicaltopo": "#636363",
    "canonical": "#756bb1",
    "tension": "#d7191c",
}
LABELS = {
    "naive": "naive",
    "canonicalres": "resolution-only topo + tension heights",
    "canonicaltopores": "resolution-only topo, raw heights",
    "canonicaltopo": "strip-topo, raw heights",
    "canonical": "canonical (product)",
    "tension": "dense tension reference",
}


def open_plot(path: Path):
    return gzip.open(path, "rt", encoding="utf-8") if path.suffix == ".gz" else path.open("r", encoding="utf-8")


def parse_plot(path: Path):
    meta = {}
    plan = {"L1": [], "L2": [], "REF": [], "RECON": []}
    soundings = []
    profiles = []
    with open_plot(path) as fh:
        for line in fh:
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
            elif parts[0] == "PLAN" and len(parts) >= 6:
                if parts[1] == "SND":
                    soundings.append((float(parts[2]), float(parts[3]), float(parts[4])))
                elif parts[1] in plan:
                    plan[parts[1]].append(((float(parts[2]), float(parts[3])), (float(parts[4]), float(parts[5]))))
            elif parts[0] == "PROFILE" and len(parts) >= 6:
                profiles.append(tuple(float(v) for v in parts[1:6]))
    return {"meta": meta, "plan": plan, "soundings": soundings, "profiles": profiles}


def add_segments(ax, segments, color, width, style="-", zorder=2, alpha=1.0):
    if segments:
        ax.add_collection(LineCollection(segments, colors=color, linewidths=width, linestyles=style,
                                         zorder=zorder, alpha=alpha))


def draw_plan(ax, row, bbox):
    meta = row["meta"]
    ax.set_facecolor("#f7fbff")
    add_segments(ax, row["plan"]["L1"], "#2b8cbe", 1.4, zorder=2, alpha=0.9)
    add_segments(ax, row["plan"]["L2"], "#084081", 1.4, zorder=2, alpha=0.9)
    add_segments(ax, row["plan"]["REF"], "#1a9850", 2.2, zorder=4, alpha=0.95)
    variant = row["file_variant"]
    add_segments(ax, row["plan"]["RECON"], COLORS[variant], 1.8, zorder=5, alpha=0.95)
    if row["soundings"]:
        ax.scatter([s[0] for s in row["soundings"]], [s[1] for s in row["soundings"]], s=7, color="#222222",
                   alpha=0.65, zorder=6)
    ax.plot([meta.get("sx1"), meta.get("sx2")], [meta.get("sy1"), meta.get("sy2")], color="#333333", lw=0.9,
            ls=":", zorder=3)
    ax.set_xlim(bbox[0], bbox[1])
    ax.set_ylim(bbox[2], bbox[3])
    ax.set_aspect("equal", adjustable="box")
    ax.grid(True, ls=":", alpha=0.28)
    ax.set_title(f"{LABELS[variant]}\nrecon {meta.get('recon_mean', float('nan')):.1f} m", fontsize=9)
    ax.tick_params(labelsize=7)


def draw_section(ax, row):
    meta = row["meta"]
    prof = row["profiles"]
    if not prof:
        ax.axis("off")
        return
    dist = [p[0] for p in prof]
    full = [p[1] for p in prof]
    held = [p[2] for p in prof]
    ax.plot(dist, full, color="#1a9850", lw=1.7, label="full surface (hidden rung pinned)")
    ax.plot(dist, held, color=COLORS[row["file_variant"]], lw=1.8, label="hold-out reconstruction")
    for level, color, name in [(meta.get("holdout"), "#1a9850", "hidden"), (meta.get("l1"), "#2b8cbe", "l1"),
                               (meta.get("l2"), "#084081", "l2")]:
        if level is not None:
            ax.axhline(level, color=color, lw=0.8, ls="--", alpha=0.65)
    ax.invert_yaxis()
    ax.grid(True, ls=":", alpha=0.35)
    ax.set_title(LABELS[row["file_variant"]], fontsize=9)
    ax.set_xlabel("distance along section (m)", fontsize=8)
    ax.set_ylabel("depth (m, downward)", fontsize=8)
    ax.tick_params(labelsize=7)


def load_rows(corpus: Path, pair: str):
    pair = Path(pair).name
    rows = []
    for variant in VARIANTS:
        path = corpus / f"{pair}.{variant}.plot.gz"
        if not path.exists():
            path = corpus / f"{pair}.{variant}.plot"
        if not path.exists():
            raise FileNotFoundError(f"missing plot rows for {pair}.{variant}")
        row = parse_plot(path)
        row["file_variant"] = variant
        rows.append(row)
    return rows


def common_bbox(rows):
    x0 = min(r["meta"]["x0"] for r in rows)
    x1 = max(r["meta"]["x1"] for r in rows)
    y0 = min(r["meta"]["y0"] for r in rows)
    y1 = max(r["meta"]["y1"] for r in rows)
    pad_x = 0.03 * (x1 - x0)
    pad_y = 0.03 * (y1 - y0)
    return x0 - pad_x, x1 + pad_x, y0 - pad_y, y1 + pad_y


def render_pair(corpus: Path, outdir: Path, pair: str):
    pair = Path(pair).name
    rows = load_rows(corpus, pair)
    bbox = common_bbox(rows)
    fig, axes = plt.subplots(2, 3, figsize=(15.5, 10.6), dpi=125)
    for ax, row in zip(axes.flat, rows):
        draw_plan(ax, row, bbox)
    handles = [
        plt.Line2D([], [], color="#1a9850", lw=2.2, label="charted hidden rung"),
        plt.Line2D([], [], color="#2b8cbe", lw=1.4, label="lower bracketing rung"),
        plt.Line2D([], [], color="#084081", lw=1.4, label="upper bracketing rung"),
        plt.Line2D([], [], color="#666666", lw=1.8, label="reconstruction (panel colour)"),
    ]
    fig.legend(handles=handles, loc="lower center", ncol=4, fontsize=8, frameon=False)
    h = rows[0]["meta"].get("holdout", float("nan"))
    fig.suptitle(f"{pair}: hidden-rung reconstruction crop (holdout {h:g} m)", fontsize=12)
    fig.tight_layout(rect=(0, 0.045, 1, 0.97))
    plan_path = outdir / f"{pair}.plan.png"
    fig.savefig(plan_path)
    plt.close(fig)

    fig, axes = plt.subplots(2, 3, figsize=(15.5, 8.6), dpi=125)
    for ax, row in zip(axes.flat, rows):
        draw_section(ax, row)
    axes.flat[0].legend(fontsize=7, loc="best")
    fig.suptitle(f"{pair}: vertical sections across the hidden-rung strip", fontsize=12)
    fig.tight_layout(rect=(0, 0.02, 1, 0.96))
    section_path = outdir / f"{pair}.section.png"
    fig.savefig(section_path)
    plt.close(fig)
    return plan_path, section_path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pairs", nargs="+", help="corpus pair names, for example GR4APP12__GR5V6K03")
    parser.add_argument("--corpus", default="backlog/glm/derivative_height_contract/corpus191_controls/render",
                        help="plot rows; the render/ subset uses one fixed window per pair so panels compare")
    parser.add_argument("--out", default="backlog/glm/derivative_height_contract/corpus191_controls/crops")
    args = parser.parse_args()
    corpus = Path(args.corpus)
    outdir = Path(args.out)
    outdir.mkdir(parents=True, exist_ok=True)
    for pair in args.pairs:
        plan, section = render_pair(corpus, outdir, pair)
        print(f"{pair}: wrote {plan} and {section}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
