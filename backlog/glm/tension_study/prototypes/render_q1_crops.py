#!/usr/bin/env python3
"""Select 5 diverse 'close' and 5 diverse 'far' 1 km reaches across real ENC charts
(GR4APP12, GR3CFQQK, US3EC08M) and render zoom crops for Task #158 Q1.

Pure plotting/selection over exported probe files and .chart files; no pipeline geometry logic.
"""
from __future__ import annotations

import json
import math
import sys
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

REPO = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(REPO / "tools"))
import chartio  # noqa: E402

STUDY = REPO / "backlog" / "glm" / "tension_study"
PROBE_DIR = STUDY / "runs" / "probe"
CROP_DIR = STUDY / "crops"
DATA_DIR = REPO / "data" / "enc" / "crossband"

CHARTS = ["GR4APP12", "GR3CFQQK", "US3EC08M"]


def parse_probe_full(path: Path):
    meta: Dict[str, str] = {}
    samples: List[Dict[str, float]] = []
    plan_recon: List[Tuple[Tuple[float, float], Tuple[float, float]]] = []
    plan_ref: List[Tuple[Tuple[float, float], Tuple[float, float]]] = []
    with path.open("r", errors="replace") as f:
        for line in f:
            if line.startswith("META "):
                toks = line.split()[1:]
                for i in range(0, len(toks) - 1, 2):
                    meta[toks[i]] = toks[i + 1]
            elif line.startswith("SAMPLE "):
                toks = line.split()[1:]
                row = {toks[i]: toks[i + 1] for i in range(0, len(toks) - 1, 2)}
                if row.get("dir") in ("1", "ref") and row.get("br") == "1":
                    samples.append({
                        "key": (round(float(row["x"]), 2), round(float(row["y"]), 2)),
                        "x": float(row["x"]),
                        "y": float(row["y"]),
                        "dev": float(row["dev"]),
                        "cross": float(row["cross"]),
                        "along": float(row["along"]),
                        "width": float(row["width"]),
                        "u": float(row["u"]),
                        "snd": float(row["snd"]),
                        "bend": float(row["bend"]),
                        "end": float(row["end"]),
                        "refcomp": int(float(row["refcomp"])),
                    })
            elif line.startswith("PLAN NAIVE "):
                toks = line.split()
                plan_recon.append(((float(toks[2]), float(toks[3])), (float(toks[4]), float(toks[5]))))
            elif line.startswith("PLAN REF "):
                toks = line.split()
                plan_ref.append(((float(toks[2]), float(toks[3])), (float(toks[4]), float(toks[5]))))
    return meta, samples, plan_recon, plan_ref


def med(vals: List[float]) -> float:
    s = sorted(vals)
    n = len(s)
    if not n:
        return float("nan")
    return s[n // 2] if n % 2 else 0.5 * (s[n // 2 - 1] + s[n // 2])


def mean(vals: List[float]) -> float:
    return sum(vals) / len(vals) if vals else float("nan")


def build_reaches(samples: List[Dict[str, float]], naive_by_key: Dict[Tuple[float, float], float],
                  chart: str, meta: Dict[str, str]) -> List[Dict]:
    reaches = []
    cur: List[Dict[str, float]] = []
    cur_comp: Optional[int] = None
    for s in samples:
        if s["refcomp"] != cur_comp or len(cur) >= 40:
            if len(cur) >= 20:
                reaches.append(cur)
            cur = [s]
            cur_comp = s["refcomp"]
        else:
            cur.append(s)
    if len(cur) >= 20:
        reaches.append(cur)

    out = []
    for idx, r in enumerate(reaches):
        naive_devs = [naive_by_key[s["key"]] for s in r if s["key"] in naive_by_key]
        if len(naive_devs) < 0.7 * len(r):
            continue
        t_mean = mean([s["dev"] for s in r])
        n_mean = mean(naive_devs)
        out.append({
            "chart": chart,
            "holdout": float(meta["holdout"]),
            "l1": float(meta["l1"]),
            "l2": float(meta["l2"]),
            "refcomp": r[0]["refcomp"],
            "reach_idx": idx,
            "n": len(r),
            "cx": mean([s["x"] for s in r]),
            "cy": mean([s["y"] for s in r]),
            "width": med([s["width"] for s in r]),
            "snd": med([s["snd"] for s in r]),
            "bend": med([s["bend"] for s in r]),
            "u": med([s["u"] for s in r]),
            "end": med([s["end"] for s in r]),
            "cross_med": med([s["cross"] for s in r]),
            "along_med": med([abs(s["along"]) for s in r]),
            "naive_m": n_mean,
            "tension_m": t_mean,
            "delta_m": t_mean - n_mean,
            "xs": [s["x"] for s in r],
            "ys": [s["y"] for s in r],
        })
    return out


def pick_unique_comp(candidates: List[Dict], count: int) -> List[Dict]:
    picked = []
    seen = set()
    for c in candidates:
        k = (c["chart"], c["refcomp"])
        if k in seen:
            continue
        seen.add(k)
        picked.append(c)
        if len(picked) >= count:
            break
    return picked


def filter_segs_bbox(segs, x0, x1, y0, y1):
    out = []
    for (ax, ay), (bx, by) in segs:
        if max(ax, bx) < x0 or min(ax, bx) > x1 or max(ay, by) < y0 or min(ay, by) > y1:
            continue
        out.append(((ax, ay), (bx, by)))
    return out


def render_crop(reach: Dict, chart_data: Dict, naive_segs, tens_segs, ref_segs, out_path: Path, tag: str):
    cx, cy = reach["cx"], reach["cy"]
    half = max(900.0, min(3200.0, 1.35 * reach["width"] + 450.0))
    x0, x1 = cx - half, cx + half
    y0, y1 = cy - half, cy + half

    fig, ax = plt.subplots(figsize=(6.5, 6.2), dpi=130)
    ax.set_facecolor("#f7fbff")

    # Land
    for lsegs in chart_data["land"]:
        lines = filter_segs_bbox(chartio.seg_lines(lsegs, chart_data), x0, x1, y0, y1)
        if lines:
            ax.add_collection(LineCollection(lines, colors="#8c7a5b", linewidths=1.2, alpha=0.8, zorder=2))

    # Chart contours
    l1, l2, h = reach["l1"], reach["l2"], reach["holdout"]
    other_lines, l1_lines, l2_lines = [], [], []
    for level, segs in chart_data["contours"]:
        if abs(level - h) < 1e-4:
            continue
        lines = filter_segs_bbox(chartio.seg_lines(segs, chart_data), x0, x1, y0, y1)
        if not lines:
            continue
        if abs(level - l1) < 1e-4:
            l1_lines.extend(lines)
        elif abs(level - l2) < 1e-4:
            l2_lines.extend(lines)
        else:
            other_lines.extend(lines)

    if other_lines:
        ax.add_collection(LineCollection(other_lines, colors="#c5cfd8", linewidths=0.7, alpha=0.75, zorder=2))
    if l1_lines:
        ax.add_collection(LineCollection(l1_lines, colors="#2b8cbe", linewidths=1.8, alpha=0.95, zorder=3))
    if l2_lines:
        ax.add_collection(LineCollection(l2_lines, colors="#084081", linewidths=1.8, alpha=0.95, zorder=3))

    # Reconstructions & truth
    ref_in = filter_segs_bbox(ref_segs, x0, x1, y0, y1)
    naive_in = filter_segs_bbox(naive_segs, x0, x1, y0, y1)
    tens_in = filter_segs_bbox(tens_segs, x0, x1, y0, y1)
    if ref_in:
        ax.add_collection(LineCollection(ref_in, colors="#1a9850", linewidths=2.3, alpha=0.95, zorder=5))
    if naive_in:
        ax.add_collection(LineCollection(naive_in, colors="#f46d43", linewidths=1.6, linestyles="--", alpha=0.9, zorder=6))
    if tens_in:
        ax.add_collection(LineCollection(tens_in, colors="#d7191c", linewidths=2.0, alpha=0.95, zorder=7))

    # Highlight the 1 km reach samples
    ax.plot(reach["xs"], reach["ys"], color="#006837", linewidth=4.2, alpha=0.35, zorder=4)

    # Soundings
    sx, sy = chart_data["scaleX"], chart_data["scaleY"]
    ox, oy = chart_data["ox"], chart_data["oy"]
    sxs, sys_, szs = [], [], []
    for ix, iy, z in chart_data["soundings"]:
        wx, wy = ox + ix / sx, oy + iy / sy
        if x0 <= wx <= x1 and y0 <= wy <= y1:
            sxs.append(wx)
            sys_.append(wy)
            szs.append(z)
    if sxs:
        ax.scatter(sxs, sys_, s=14, color="#222222", alpha=0.75, zorder=8)
        # Label up to 35 soundings nearest to centroid so plot stays readable
        order = sorted(range(len(sxs)), key=lambda i: (sxs[i] - cx) ** 2 + (sys_[i] - cy) ** 2)[:35]
        for i in order:
            ax.text(sxs[i] + 0.012 * half, sys_[i] + 0.012 * half, f"{szs[i]:.1f}",
                    fontsize=6.5, color="#111111", zorder=9)

    # Dummy handles for legend
    ax.plot([], [], color="#2b8cbe", lw=1.8, label=f"l1={l1:g}m")
    ax.plot([], [], color="#084081", lw=1.8, label=f"l2={l2:g}m")
    ax.plot([], [], color="#1a9850", lw=2.3, label=f"truth={h:g}m")
    ax.plot([], [], color="#f46d43", lw=1.6, ls="--", label=f"naive ({reach['naive_m']:.1f}m)")
    ax.plot([], [], color="#d7191c", lw=2.0, label=f"tension_s2.5 ({reach['tension_m']:.1f}m)")
    ax.scatter([], [], s=14, color="#222222", label="SOUNDG")

    ax.set_xlim(x0, x1)
    ax.set_ylim(y0, y1)
    ax.set_aspect("equal", adjustable="box")
    ax.legend(loc="upper right", fontsize=7.5, framealpha=0.9)
    ax.grid(True, linestyle=":", alpha=0.35)
    ax.set_xlabel("x (m)")
    ax.set_ylabel("y (m)")
    ax.set_title(
        f"{tag} | {reach['chart']} rc={reach['refcomp']} (holdout {h:g}m)\n"
        f"W={reach['width']:.0f}m, snd={reach['snd']:.0f}m, bend={reach['bend']:.0f}°, u={reach['u']:.2f}",
        fontsize=9.5,
    )
    fig.tight_layout()
    fig.savefig(out_path)
    plt.close(fig)


def main():
    CROP_DIR.mkdir(parents=True, exist_ok=True)
    by_chart_reaches: Dict[str, List[Dict]] = {}
    cache = {}

    for ch in CHARTS:
        meta_n, samp_n, naive_segs, _ = parse_probe_full(PROBE_DIR / f"{ch}.naive.txt")
        meta_t, samp_t, tens_segs, ref_segs = parse_probe_full(PROBE_DIR / f"{ch}.tension_s2.5.txt")
        naive_by_key = {s["key"]: s["dev"] for s in samp_n}
        reaches = build_reaches(samp_t, naive_by_key, ch, meta_t)
        by_chart_reaches[ch] = reaches
        chart_data = chartio.parse_chart(str(DATA_DIR / f"{ch}.chart"))
        cache[ch] = (chart_data, naive_segs, tens_segs, ref_segs)

    # Select 5 diverse CLOSE reaches (2 GR4, 2 GR3, 1 US3), width >= 150m
    close_picks = []
    for ch, k in [("GR4APP12", 2), ("GR3CFQQK", 2), ("US3EC08M", 1)]:
        cands = [r for r in by_chart_reaches[ch] if r["width"] >= 150.0]
        cands.sort(key=lambda r: r["tension_m"])
        close_picks.extend(pick_unique_comp(cands, k))

    # Select 5 diverse FAR reaches (2 GR4, 2 GR3, 1 US3):
    # - GR4: worst overall + worst regression vs naive
    # - GR3: worst overall + worst regression vs naive
    # - US3: worst reach with nearby soundings or overall worst
    far_picks = []
    for ch in ["GR4APP12", "GR3CFQQK"]:
        cands = sorted(by_chart_reaches[ch], key=lambda r: -r["tension_m"])
        p1 = pick_unique_comp(cands, 1)
        far_picks.extend(p1)
        seen_rc = {p["refcomp"] for p in p1}
        reg_cands = sorted([r for r in by_chart_reaches[ch] if r["refcomp"] not in seen_rc],
                           key=lambda r: -r["delta_m"])
        far_picks.extend(pick_unique_comp(reg_cands, 1))
    us3_cands = sorted(by_chart_reaches["US3EC08M"], key=lambda r: -r["tension_m"])
    far_picks.extend(pick_unique_comp(us3_cands, 1))

    manifest = {"close": [], "far": []}
    for group_name, picks in [("close", close_picks), ("far", far_picks)]:
        print(f"\n=== Q1 {group_name.upper()} REACHES ===")
        print(f"{'#':>2s} {'chart':10s} {'H':>4s} {'rc':>4s} {'centroid':>18s} {'W':>6s} {'snd':>6s} {'bend':>5s} {'u':>5s} {'naive':>7s} {'tens':>7s} {'delta':>7s} crop")
        for idx, r in enumerate(picks, 1):
            fname = f"q1_{group_name}_{idx}_{r['chart']}_rc{r['refcomp']}.png"
            out_path = CROP_DIR / fname
            chart_data, naive_segs, tens_segs, ref_segs = cache[r["chart"]]
            render_crop(r, chart_data, naive_segs, tens_segs, ref_segs, out_path,
                        f"Q1 {group_name.upper()} #{idx}")
            r_clean = {k: v for k, v in r.items() if k not in ("xs", "ys")}
            r_clean["crop"] = str(out_path.relative_to(REPO))
            manifest[group_name].append(r_clean)
            print(f"{idx:2d} {r['chart']:10s} {r['holdout']:4.1f} {r['refcomp']:4d} "
                  f"({r['cx']:7.0f},{r['cy']:7.0f}) {r['width']:6.0f} {r['snd']:6.0f} "
                  f"{r['bend']:5.0f} {r['u']:5.2f} {r['naive_m']:7.1f} {r['tension_m']:7.1f} "
                  f"{r['delta_m']:+7.1f} {r_clean['crop']}")

    (CROP_DIR / "q1_reaches.json").write_text(json.dumps(manifest, indent=2))
    print(f"\nSaved manifest to {CROP_DIR / 'q1_reaches.json'}")


if __name__ == "__main__":
    main()
