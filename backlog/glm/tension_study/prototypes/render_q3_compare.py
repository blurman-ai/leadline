#!/usr/bin/env python3
"""Evaluate Q3 levers (navier_s2.5, power1.5, navier_p1.5, amle400) on the exact 5 Q1 FAR reaches
and render side-by-side before (tension_s2.5) vs after (navier_p1.5) zoom crops.

Pure analysis & plotting over exported probe dumps and .chart files.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path
from typing import Dict, List, Tuple

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

REPO = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(REPO / "tools"))
import chartio  # noqa: E402

STUDY = REPO / "backlog" / "glm" / "tension_study"
PROBE_DIR = STUDY / "runs" / "probe"
Q3_DIR = STUDY / "runs" / "q3"
CROP_DIR = STUDY / "crops"
DATA_DIR = REPO / "data" / "enc" / "crossband"


def parse_probe_samples_and_segs(path: Path):
    by_key: Dict[Tuple[float, float], float] = {}
    recon_segs = []
    ref_segs = []
    with path.open("r", errors="replace") as f:
        for line in f:
            if line.startswith("SAMPLE "):
                toks = line.split()[1:]
                row = {toks[i]: toks[i + 1] for i in range(0, len(toks) - 1, 2)}
                if row.get("dir") in ("1", "ref") and row.get("br") == "1":
                    k = (round(float(row["x"]), 2), round(float(row["y"]), 2))
                    by_key[k] = float(row["dev"])
            elif line.startswith("PLAN NAIVE "):
                toks = line.split()
                recon_segs.append(((float(toks[2]), float(toks[3])), (float(toks[4]), float(toks[5]))))
            elif line.startswith("PLAN REF "):
                toks = line.split()
                ref_segs.append(((float(toks[2]), float(toks[3])), (float(toks[4]), float(toks[5]))))
    return by_key, recon_segs, ref_segs


def get_reach_keys(probe_path: Path, target_rc: int, target_cx: float, target_cy: float) -> List[Tuple[float, float]]:
    samples = []
    with probe_path.open("r", errors="replace") as f:
        for line in f:
            if not line.startswith("SAMPLE "):
                continue
            toks = line.split()[1:]
            row = {toks[i]: toks[i + 1] for i in range(0, len(toks) - 1, 2)}
            if row.get("dir") in ("1", "ref") and row.get("br") == "1" and int(float(row["refcomp"])) == target_rc:
                samples.append((round(float(row["x"]), 2), round(float(row["y"]), 2)))
    best_chunk = []
    best_dist = 1e18
    for i in range(0, len(samples), 40):
        chunk = samples[i:i + 40]
        if len(chunk) < 20:
            continue
        cx = sum(p[0] for p in chunk) / len(chunk)
        cy = sum(p[1] for p in chunk) / len(chunk)
        d = (cx - target_cx) ** 2 + (cy - target_cy) ** 2
        if d < best_dist:
            best_dist = d
            best_chunk = chunk
    return best_chunk


def filter_segs_bbox(segs, x0, x1, y0, y1):
    return [((ax, ay), (bx, by)) for (ax, ay), (bx, by) in segs
            if not (max(ax, bx) < x0 or min(ax, bx) > x1 or max(ay, by) < y0 or min(ay, by) > y1)]


def draw_panel(ax, reach, chart_data, segs, ref_segs, keys, label, err_m, color):
    cx, cy = reach["cx"], reach["cy"]
    half = max(900.0, min(3200.0, 1.35 * reach["width"] + 450.0))
    x0, x1, y0, y1 = cx - half, cx + half, cy - half, cy + half
    ax.set_facecolor("#f7fbff")

    for lsegs in chart_data["land"]:
        lines = filter_segs_bbox(chartio.seg_lines(lsegs, chart_data), x0, x1, y0, y1)
        if lines:
            ax.add_collection(LineCollection(lines, colors="#8c7a5b", linewidths=1.1, alpha=0.8, zorder=2))

    l1, l2, h = reach["l1"], reach["l2"], reach["holdout"]
    other, l1l, l2l = [], [], []
    for level, csegs in chart_data["contours"]:
        if abs(level - h) < 1e-4:
            continue
        lines = filter_segs_bbox(chartio.seg_lines(csegs, chart_data), x0, x1, y0, y1)
        if abs(level - l1) < 1e-4:
            l1l.extend(lines)
        elif abs(level - l2) < 1e-4:
            l2l.extend(lines)
        else:
            other.extend(lines)
    if other:
        ax.add_collection(LineCollection(other, colors="#c5cfd8", linewidths=0.7, alpha=0.75, zorder=2))
    if l1l:
        ax.add_collection(LineCollection(l1l, colors="#2b8cbe", linewidths=1.7, zorder=3))
    if l2l:
        ax.add_collection(LineCollection(l2l, colors="#084081", linewidths=1.7, zorder=3))

    ref_in = filter_segs_bbox(ref_segs, x0, x1, y0, y1)
    rec_in = filter_segs_bbox(segs, x0, x1, y0, y1)
    if ref_in:
        ax.add_collection(LineCollection(ref_in, colors="#1a9850", linewidths=2.2, zorder=5))
    if rec_in:
        ax.add_collection(LineCollection(rec_in, colors=color, linewidths=2.0, zorder=6))
    ax.plot([p[0] for p in keys], [p[1] for p in keys], color="#006837", lw=4.2, alpha=0.30, zorder=4)

    sx, sy, ox, oy = chart_data["scaleX"], chart_data["scaleY"], chart_data["ox"], chart_data["oy"]
    sxs, sys_, szs = [], [], []
    for ix, iy, z in chart_data["soundings"]:
        wx, wy = ox + ix / sx, oy + iy / sy
        if x0 <= wx <= x1 and y0 <= wy <= y1:
            sxs.append(wx)
            sys_.append(wy)
            szs.append(z)
    if sxs:
        ax.scatter(sxs, sys_, s=12, color="#222222", alpha=0.75, zorder=7)
        order = sorted(range(len(sxs)), key=lambda i: (sxs[i] - cx) ** 2 + (sys_[i] - cy) ** 2)[:30]
        for i in order:
            ax.text(sxs[i] + 0.012 * half, sys_[i] + 0.012 * half, f"{szs[i]:.1f}", fontsize=6.5, zorder=8)

    ax.plot([], [], color="#1a9850", lw=2.2, label=f"truth={h:g}m")
    ax.plot([], [], color=color, lw=2.0, label=f"{label} ({err_m:.1f}m)")
    ax.set_xlim(x0, x1)
    ax.set_ylim(y0, y1)
    ax.set_aspect("equal", adjustable="box")
    ax.legend(loc="upper right", fontsize=8, framealpha=0.9)
    ax.grid(True, ls=":", alpha=0.35)
    ax.set_title(f"{label}: {err_m:.1f} m", fontsize=10)


def main():
    manifest = json.loads((CROP_DIR / "q1_reaches.json").read_text())
    far = manifest["far"]

    cache = {}
    for ch in sorted({r["chart"] for r in far}):
        chart_data = chartio.parse_chart(str(DATA_DIR / f"{ch}.chart"))
        base = parse_probe_samples_and_segs(PROBE_DIR / f"{ch}.tension_s2.5.txt")
        naive = parse_probe_samples_and_segs(PROBE_DIR / f"{ch}.naive.txt")
        q3 = {}
        for v in ["navier_s2.5", "power1.5", "navier_p1.5", "amle400"]:
            p = Q3_DIR / f"{ch}.{v}.txt"
            if p.exists():
                q3[v] = parse_probe_samples_and_segs(p)
        cache[ch] = (chart_data, naive, base, q3)

    print(f"{'#':>2s} {'chart':10s} {'rc':>4s} {'naive':>7s} {'s2.5':>7s} {'navier':>7s} {'pow1.5':>7s} {'nav_p15':>7s} {'d%_s25':>8s} {'d%_nai':>8s} crop")
    q3_rows = []
    for idx, r in enumerate(far, 1):
        ch = r["chart"]
        chart_data, naive, base, q3 = cache[ch]
        keys = get_reach_keys(PROBE_DIR / f"{ch}.tension_s2.5.txt", r["refcomp"], r["cx"], r["cy"])

        def mean_on(by_key):
            vals = [by_key[k] for k in keys if k in by_key]
            return sum(vals) / len(vals) if vals else float("nan")

        e_naive = mean_on(naive[0])
        e_base = mean_on(base[0])
        e_nav = mean_on(q3["navier_s2.5"][0]) if "navier_s2.5" in q3 else float("nan")
        e_pow = mean_on(q3["power1.5"][0]) if "power1.5" in q3 else float("nan")
        e_np = mean_on(q3["navier_p1.5"][0]) if "navier_p1.5" in q3 else float("nan")
        d_s25 = 100.0 * (e_np - e_base) / e_base
        d_nai = 100.0 * (e_np - e_naive) / e_naive

        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.2, 5.8), dpi=130)
        draw_panel(ax1, r, chart_data, base[1], base[2], keys, "BEFORE: tension_s2.5", e_base, "#d7191c")
        draw_panel(ax2, r, chart_data, q3["navier_p1.5"][1], base[2], keys,
                   "AFTER: navier + Dean p=1.5", e_np, "#7b3294")
        fig.suptitle(
            f"Q3 FAR #{idx} | {ch} rc={r['refcomp']} (H={r['holdout']:g}m, W={r['width']:.0f}m, snd={r['snd']:.0f}m) "
            f"| Δ vs s2.5: {d_s25:+.1f}% (vs naive: {d_nai:+.1f}%)",
            fontsize=11,
        )
        fig.tight_layout()
        out_path = CROP_DIR / f"q3_compare_{idx}_{ch}_rc{r['refcomp']}.png"
        fig.savefig(out_path)
        plt.close(fig)

        print(f"{idx:2d} {ch:10s} {r['refcomp']:4d} {e_naive:7.1f} {e_base:7.1f} {e_nav:7.1f} "
              f"{e_pow:7.1f} {e_np:7.1f} {d_s25:+7.1f}% {d_nai:+7.1f}% {out_path.relative_to(REPO)}")
        q3_rows.append({
            "idx": idx, "chart": ch, "refcomp": r["refcomp"],
            "naive": e_naive, "s2.5": e_base, "navier": e_nav, "power1.5": e_pow, "navier_p1.5": e_np,
            "delta_vs_s25_pct": d_s25, "delta_vs_naive_pct": d_nai,
            "crop": str(out_path.relative_to(REPO)),
        })
    (CROP_DIR / "q3_results.json").write_text(json.dumps(q3_rows, indent=2))


if __name__ == "__main__":
    main()
