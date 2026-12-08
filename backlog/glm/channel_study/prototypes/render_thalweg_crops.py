#!/usr/bin/env python3
"""Q1 eyes for the channel study: render plan-view zoom crops at the reaches where the opt-in
`--tension-thalweg 1.0` hook (P6+P7) most regresses or most improves the hidden-isobath deviation,
comparing `tension` (current defaults) vs `tension_thalweg1` plans against the charted truth.

Pure plotting/selection over exported probe files (baseline snapshot) and .chart files; no pipeline
geometry logic (CLAUDE.md: logic in C++, Python only draws).

    python3 backlog/glm/channel_study/prototypes/render_thalweg_crops.py [top_n]
"""
from __future__ import annotations

import sys
from collections import defaultdict
from pathlib import Path
from typing import Dict, List, Tuple

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

REPO = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(REPO / "tools"))
import chartio  # noqa: E402

BASE = REPO / "backlog" / "glm" / "channel_study" / "runs" / "baseline"
CROPS = REPO / "backlog" / "glm" / "channel_study" / "crops"
DATA = REPO / "data" / "enc" / "crossband"
CHARTS = ["US3EC08M", "JP34NC8G", "GR4APP12", "GR3CFQQK", "AU439145", "trench_80"]


def parse_probe(path: Path):
    """(meta, samples, recon plan segments, truth plan segments) of one naive_worst_probe dump."""
    meta: Dict[str, float] = {}
    samples: Dict[Tuple[float, float], Tuple] = {}
    recon, ref = [], []
    with path.open(errors="replace") as f:
        for line in f:
            if line.startswith("META "):
                t = line.split()
                meta = {t[i]: float(t[i + 1]) for i in range(1, len(t) - 1, 2) if t[i] in ("holdout", "l1", "l2")}
            elif line.startswith("SAMPLE "):
                t = line.split()[1:]
                r = {t[i]: t[i + 1] for i in range(0, len(t) - 1, 2)}
                if r.get("dir") in ("1", "ref") and r.get("br") == "1":
                    key = (round(float(r["x"]), 1), round(float(r["y"]), 1))
                    samples[key] = (float(r["dev"]), int(float(r.get("refcomp", -1))), float(r["x"]),
                                    float(r["y"]), float(r.get("width", 0.0)), float(r.get("snd", 0.0)))
            elif line.startswith("PLAN NAIVE "):
                t = line.split()
                recon.append(((float(t[2]), float(t[3])), (float(t[4]), float(t[5]))))
            elif line.startswith("PLAN REF "):
                t = line.split()
                ref.append(((float(t[2]), float(t[3])), (float(t[4]), float(t[5]))))
    return meta, samples, recon, ref


def reach_deltas(samples_a: Dict, samples_b: Dict, min_n: int = 3):
    """Per-refcomp mean/worst dev delta between variant b and a, plus reach location."""
    sums = defaultdict(lambda: [0.0, 0, 0.0])  # rc -> [sum_delta, n, worst]
    loc = {}
    for key, (dev_a, rc, x, y, w, snd) in samples_a.items():
        if key not in samples_b:
            continue
        d = samples_b[key][0] - dev_a
        sums[rc][0] += d
        sums[rc][1] += 1
        sums[rc][2] = max(sums[rc][2], d)
        loc[rc] = (x, y, w, snd)
    return [(s / n, n, worst, rc, *loc[rc]) for rc, (s, n, worst) in sums.items() if n >= min_n]


def filter_segs(segs, box):
    x0, x1, y0, y1 = box
    return [s for s in segs if not (max(s[0][0], s[1][0]) < x0 or min(s[0][0], s[1][0]) > x1
                                    or max(s[0][1], s[1][1]) < y0 or min(s[0][1], s[1][1]) > y1)]


def render(chart: str, center: Tuple[float, float], half: float, meta: Dict, chart_data: Dict,
           tens_segs: List, thw_segs: List, ref_segs: List, stats: str, out_path: Path):
    cx, cy = center
    box = (cx - half, cx + half, cy - half, cy + half)
    fig, ax = plt.subplots(figsize=(6.5, 6.2), dpi=130)
    ax.set_facecolor("#f7fbff")

    l1, l2, h = meta.get("l1", 0.0), meta.get("l2", 0.0), meta.get("holdout", 0.0)
    other, l1l, l2l = [], [], []
    for level, segs in chart_data["contours"]:
        lines = filter_segs(chartio.seg_lines(segs, chart_data), box)
        if not lines:
            continue
        if abs(level - h) < 1e-4:
            continue
        (l1l if abs(level - l1) < 1e-4 else l2l if abs(level - l2) < 1e-4 else other).extend(lines)
    if other:
        ax.add_collection(LineCollection(other, colors="#c5cfd8", linewidths=0.7, alpha=0.75, zorder=2))
    if l1l:
        ax.add_collection(LineCollection(l1l, colors="#2b8cbe", linewidths=1.8, alpha=0.95, zorder=3))
    if l2l:
        ax.add_collection(LineCollection(l2l, colors="#084081", linewidths=1.8, alpha=0.95, zorder=3))

    if ref_segs:
        ax.add_collection(LineCollection(filter_segs(ref_segs, box), colors="#1a9850", linewidths=2.3, alpha=0.95, zorder=5))
    if tens_segs:
        ax.add_collection(LineCollection(filter_segs(tens_segs, box), colors="#f46d43", linewidths=1.5,
                                         linestyles="--", alpha=0.9, zorder=6))
    if thw_segs:
        ax.add_collection(LineCollection(filter_segs(thw_segs, box), colors="#762a83", linewidths=1.8, alpha=0.95, zorder=7))

    ox, oy, sx, sy = chart_data["ox"], chart_data["oy"], chart_data["scaleX"], chart_data["scaleY"]
    sxs, sys_, szs = [], [], []
    for ix, iy, z in chart_data["soundings"]:
        wx, wy = ox + ix / sx, oy + iy / sy
        if box[0] <= wx <= box[1] and box[2] <= wy <= box[3]:
            sxs.append(wx), sys_.append(wy), szs.append(z)
    if sxs:
        ax.scatter(sxs, sys_, s=14, color="#222222", alpha=0.75, zorder=8)
        for i in sorted(range(len(sxs)), key=lambda i: (sxs[i] - cx) ** 2 + (sys_[i] - cy) ** 2)[:35]:
            ax.text(sxs[i] + 0.012 * half, sys_[i] + 0.012 * half, f"{szs[i]:.1f}", fontsize=6.5, color="#111111", zorder=9)

    ax.plot([], [], color="#2b8cbe", lw=1.8, label=f"l1={l1:g}m")
    ax.plot([], [], color="#084081", lw=1.8, label=f"l2={l2:g}m")
    ax.plot([], [], color="#1a9850", lw=2.3, label=f"truth={h:g}m")
    ax.plot([], [], color="#f46d43", lw=1.5, ls="--", label="tension (defaults)")
    ax.plot([], [], color="#762a83", lw=1.8, label="tension+thalweg1")
    ax.scatter([], [], s=14, color="#222222", label="SOUNDG")
    ax.set_xlim(box[0], box[1]); ax.set_ylim(box[2], box[3])
    ax.set_aspect("equal", adjustable="box")
    ax.legend(loc="upper right", fontsize=7.5, framealpha=0.9)
    ax.grid(True, linestyle=":", alpha=0.35)
    ax.set_xlabel("x (m)"); ax.set_ylabel("y (m)")
    ax.set_title(f"{chart} @ ({cx:.0f},{cy:.0f}) half={half:.0f}m | {stats}", fontsize=9)
    fig.tight_layout()
    fig.savefig(out_path)
    plt.close(fig)


def main():
    top_n = int(sys.argv[1]) if len(sys.argv) > 1 else 3
    CROPS.mkdir(parents=True, exist_ok=True)
    manifest = []
    for chart in CHARTS:
        d = BASE / ("probe" if chart != "trench_80" else "focus")
        stem = d / chart
        if not (stem.with_suffix(".tension.txt")).exists():
            stem = d / f"{chart}.tension"  # keep stem without suffix juggling below
            stem = d / chart
        meta_a, samp_a, tens_segs, ref_segs = parse_probe(Path(f"{stem}.tension.txt"))
        _, samp_b, thw_segs, _ = parse_probe(Path(f"{stem}.tension_thalweg1.txt"))
        rows = reach_deltas(samp_a, samp_b)
        rows.sort(key=lambda r: -r[0])
        picks = rows[:top_n] + rows[-2:]
        for mean, n, worst, rc, x, y, w, snd in picks:
            kind = "REGRESS" if mean > 0 else "improve"
            half = max(900.0, min(3200.0, 1.35 * w + 450.0))
            name = f"q1_{kind}_{chart}_rc{rc}_{x:.0f}_{y:.0f}.png"
            stats = f"rc={rc} n={n} meanΔ={mean:+.1f}m worstΔ={worst:+.1f}m W≈{w:.0f}m snd≈{snd:.0f}m"
            out = CROPS / name
            render(chart, (x, y), half, meta_a, chartio.parse_chart(str(DATA / f"{chart}.chart")),
                   tens_segs, thw_segs, ref_segs, stats, out)
            manifest.append({"chart": chart, "rc": rc, "x": x, "y": y, "half": half, "mean_delta": mean,
                             "worst_delta": worst, "n": n, "crop": str(out.relative_to(REPO))})
            print(f"{kind:7s} {chart:10s} rc={rc:<5d} ({x:.0f},{y:.0f}) meanΔ={mean:+7.1f} worstΔ={worst:+7.1f} -> {name}")
    (CROPS / "q1_thalweg_crops.json").write_text(__import__("json").dumps(manifest, indent=2))
    print(f"\n{len(manifest)} crops -> {CROPS}")


if __name__ == "__main__":
    main()
