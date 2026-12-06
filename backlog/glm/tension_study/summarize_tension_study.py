#!/usr/bin/env python3
"""Incremental summarizer for backlog/glm/tension_study.

Reads whatever completed logs exist under `--runs` and writes:
  1. summary_probe.tsv        — per (chart, variant) hidden-isobath + terrain-stratified metrics
  2. summary_local_oracle.tsv — per-chart local reach movability & spatially-varying tension oracle
  3. summary_crossband.tsv    — per (pair, variant) 2-axis crossband metrics (shape + Band-5 guard)
  4. Updates auto-generated tables between <!-- BEGIN AUTO --> and <!-- END AUTO --> in REPORT.md.

Pure stdlib + numpy (no scipy). Safe to run repeatedly during or after an interrupted run.
"""

from __future__ import annotations

import argparse
import math
import re
from collections import defaultdict
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import numpy as np

TENSION_SCALE_VARIANTS = [
    ("tension_s0.5", 0.5),
    ("tension_s1.0", 1.0),
    ("tension_s2.5", 2.5),
    ("tension_s5.0", 5.0),
    ("tension_s10.0", 10.0),
]


def parse_time_log(log_path: Path) -> Tuple[Optional[float], Optional[int]]:
    if not log_path.exists():
        return None, None
    wall = None
    rss = None
    for line in log_path.read_text(errors="replace").splitlines():
        m = re.match(r"^TIME wall=([0-9.]+) rss=(\d+)", line.strip())
        if m:
            wall = float(m.group(1))
            rss = int(m.group(2))
    return wall, rss


def parse_probe_file(data_path: Path):
    meta: Dict[str, str] = {}
    iso_recon: Dict[str, float] = {}
    ref_samples: List[Dict[str, float]] = []
    with data_path.open("r", errors="replace") as f:
        for line in f:
            if line.startswith("META "):
                toks = line.split()[1:]
                for i in range(0, len(toks) - 1, 2):
                    meta[toks[i]] = toks[i + 1]
            elif line.startswith("ISOEYE naive "):
                toks = line.split()[2:]
                for i in range(0, len(toks) - 1, 2):
                    iso_recon[toks[i]] = float(toks[i + 1])
            elif line.startswith("SAMPLE "):
                toks = line.split()[1:]
                row: Dict[str, str] = {}
                for i in range(0, len(toks) - 1, 2):
                    row[toks[i]] = toks[i + 1]
                # dir 0 = recon->ref, dir 1 = ref->recon
                if row.get("dir") in ("1", "ref") and row.get("br") == "1":
                    ref_samples.append(
                        {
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
                            "refcomp": float(row["refcomp"]),
                        }
                    )
    return meta, iso_recon, ref_samples


def mean_or_nan(vals: List[float]) -> float:
    return float(np.mean(vals)) if vals else float("nan")


def fmt(v: Optional[float], digits: int = 1) -> str:
    if v is None or math.isnan(v):
        return "-"
    return f"{v:.{digits}f}"


def stratify_ref(samples: List[Dict[str, float]]) -> Dict[str, float]:
    if not samples:
        return {}
    widths = np.array([s["width"] for s in samples])
    med_w = float(np.median(widths))
    return {
        "narrow": mean_or_nan([s["dev"] for s in samples if s["width"] < med_w]),
        "wide": mean_or_nan([s["dev"] for s in samples if s["width"] >= med_w]),
        "snd_near": mean_or_nan([s["dev"] for s in samples if s["snd"] < 0.5 * max(s["width"], 1.0)]),
        "snd_far": mean_or_nan([s["dev"] for s in samples if s["snd"] >= 0.5 * max(s["width"], 1.0)]),
        "straight": mean_or_nan([s["dev"] for s in samples if s["bend"] < 15.0]),
        "curved": mean_or_nan([s["dev"] for s in samples if s["bend"] >= 15.0]),
        "u_shallow": mean_or_nan([s["dev"] for s in samples if s["u"] < 0.35]),
        "u_mid": mean_or_nan([s["dev"] for s in samples if 0.35 <= s["u"] <= 0.65]),
        "u_deep": mean_or_nan([s["dev"] for s in samples if s["u"] > 0.65]),
        "near_end": mean_or_nan([s["dev"] for s in samples if s["end"] < 2.0 * max(s["width"], 1.0)]),
        "interior": mean_or_nan([s["dev"] for s in samples if s["end"] >= 2.0 * max(s["width"], 1.0)]),
        "med_w": med_w,
    }


def summarize_probes(runs_dir: Path, out_dir: Path):
    probe_dir = runs_dir / "probe"
    rows = []
    # chart -> variant -> ref_samples
    chart_samples: Dict[str, Dict[str, List[Dict[str, float]]]] = defaultdict(dict)

    if probe_dir.exists():
        for log_path in sorted(probe_dir.glob("*.log")):
            wall, rss = parse_time_log(log_path)
            if wall is None:
                continue
            stem = log_path.name[: -len(".log")]
            if "." not in stem:
                continue
            chart, variant = stem.split(".", 1)
            data_path = probe_dir / f"{stem}.txt"
            if not data_path.exists():
                continue
            meta, iso, ref_samples = parse_probe_file(data_path)
            strat = stratify_ref(ref_samples)
            chart_samples[chart][variant] = ref_samples
            rows.append(
                {
                    "chart": chart,
                    "variant": variant,
                    "holdout": float(meta.get("holdout", "nan")),
                    "recon_mean": float(meta.get("recon_br_mean", "nan")),
                    "recon_p95": float(meta.get("recon_br_p95", "nan")),
                    "ref_mean": float(meta.get("ref_br_mean", "nan")),
                    "ref_p95": float(meta.get("ref_br_p95", "nan")),
                    "comps": int(iso.get("comps", -1)),
                    "tiny": int(iso.get("tiny", -1)),
                    "turn_deg": iso.get("mean_turn_deg", float("nan")),
                    "turn_per_km": iso.get("turn_deg_per_km", float("nan")),
                    "wall_s": wall,
                    "rss_kb": rss or 0,
                    **strat,
                }
            )

    tsv_path = out_dir / "summary_probe.tsv"
    cols = [
        "chart", "variant", "holdout", "recon_mean", "recon_p95", "ref_mean", "ref_p95",
        "comps", "tiny", "turn_deg", "turn_per_km", "med_w",
        "narrow", "wide", "snd_near", "snd_far", "straight", "curved",
        "u_shallow", "u_mid", "u_deep", "near_end", "interior", "wall_s", "rss_kb",
    ]
    with tsv_path.open("w") as f:
        f.write("\t".join(cols) + "\n")
        for r in rows:
            f.write("\t".join(str(r.get(c, "")) for c in cols) + "\n")

    # Local oracle & movability analysis across tension_s* variants
    oracle_rows = []
    for chart, vmap in sorted(chart_samples.items()):
        avail = [(name, scale) for name, scale in TENSION_SCALE_VARIANTS if name in vmap and vmap[name]]
        if len(avail) < 2:
            continue
        # Align ref samples by exact (round(x,2), round(y,2)) key
        keyed = {}
        for name, _ in avail:
            keyed[name] = {(round(s["x"], 2), round(s["y"], 2)): s for s in vmap[name]}
        common_keys = sorted(set.intersection(*(set(m.keys()) for m in keyed.values())))
        if not common_keys:
            continue

        # Reference metadata from default or first available
        ref_v = "tension_s2.5" if "tension_s2.5" in keyed else avail[0][0]
        base_devs = np.array([keyed[ref_v][k]["dev"] for k in common_keys])
        dev_mat = np.array([[keyed[name][k]["dev"] for k in common_keys] for name, _ in avail])  # (V, N)
        scales = np.array([scale for _, scale in avail])

        global_means = dev_mat.mean(axis=1)
        best_global_idx = int(np.argmin(global_means))
        best_global_scale = float(scales[best_global_idx])
        best_global_mean = float(global_means[best_global_idx])

        # Per-sample oracle
        sample_best_idx = np.argmin(dev_mat, axis=0)
        sample_oracle_devs = dev_mat[sample_best_idx, np.arange(len(common_keys))]
        sample_oracle_mean = float(sample_oracle_devs.mean())

        # Per-1km-reach oracle: group consecutive samples along refcomp into chunks of 40 (40 * 25m = 1km)
        # Preserve original order of ref_v
        ordered_keys = [
            (round(s["x"], 2), round(s["y"], 2))
            for s in vmap[ref_v]
            if (round(s["x"], 2), round(s["y"], 2)) in keyed[avail[0][0]]
        ]
        # Deduplicate while preserving order
        seen = set()
        uniq_ordered = []
        for k in ordered_keys:
            if k not in seen and all(k in keyed[n] for n, _ in avail):
                seen.add(k)
                uniq_ordered.append(k)

        reaches: List[List[Tuple[float, float]]] = []
        cur_comp = None
        cur_chunk: List[Tuple[float, float]] = []
        for k in uniq_ordered:
            comp = keyed[ref_v][k]["refcomp"]
            if comp != cur_comp or len(cur_chunk) >= 40:
                if cur_chunk:
                    reaches.append(cur_chunk)
                cur_chunk = [k]
                cur_comp = comp
            else:
                cur_chunk.append(k)
        if cur_chunk:
            reaches.append(cur_chunk)

        reach_base = []
        reach_oracle = []
        bad_reaches = 0
        movable_10 = 0
        movable_25 = 0
        low_t_wins_w, high_t_wins_w = [], []
        low_t_wins_snd, high_t_wins_snd = [], []
        low_t_wins_bend, high_t_wins_bend = [], []

        reach_base_all = [float(np.mean([keyed[ref_v][k]["dev"] for k in ch])) for ch in reaches]
        p75_reach = float(np.percentile(reach_base_all, 75)) if reach_base_all else 0.0

        for ch, b_mean in zip(reaches, reach_base_all):
            v_means = [float(np.mean([keyed[name][k]["dev"] for k in ch])) for name, _ in avail]
            best_vi = int(np.argmin(v_means))
            o_mean = v_means[best_vi]
            reach_base.append(b_mean)
            reach_oracle.append(o_mean)
            if b_mean >= p75_reach and b_mean > 1.0:
                bad_reaches += 1
                gain = (b_mean - o_mean) / b_mean
                if gain >= 0.10:
                    movable_10 += 1
                if gain >= 0.25:
                    movable_25 += 1
            win_scale = scales[best_vi]
            med_w = float(np.median([keyed[ref_v][k]["width"] for k in ch]))
            med_snd = float(np.median([keyed[ref_v][k]["snd"] for k in ch]))
            med_bend = float(np.median([keyed[ref_v][k]["bend"] for k in ch]))
            if win_scale <= 1.0:
                low_t_wins_w.append(med_w)
                low_t_wins_snd.append(med_snd)
                low_t_wins_bend.append(med_bend)
            elif win_scale >= 5.0:
                high_t_wins_w.append(med_w)
                high_t_wins_snd.append(med_snd)
                high_t_wins_bend.append(med_bend)

        # Weighted reach oracle mean across samples
        reach_oracle_weighted = float(
            sum(o * len(ch) for o, ch in zip(reach_oracle, reaches)) / max(sum(len(ch) for ch in reaches), 1)
        )

        oracle_rows.append(
            {
                "chart": chart,
                "n_samples": len(common_keys),
                "n_reaches": len(reaches),
                "n_scales": len(avail),
                "default_mean": float(base_devs.mean()),
                "best_global_scale": best_global_scale,
                "best_global_mean": best_global_mean,
                "reach_oracle_mean": reach_oracle_weighted,
                "sample_oracle_mean": sample_oracle_mean,
                "oracle_gain_pct": 100.0 * (best_global_mean - reach_oracle_weighted) / max(best_global_mean, 1e-9),
                "bad_reaches": bad_reaches,
                "bad_movable_10pct": movable_10,
                "bad_movable_25pct": movable_25,
                "low_t_n": len(low_t_wins_w),
                "low_t_med_w": float(np.median(low_t_wins_w)) if low_t_wins_w else float("nan"),
                "high_t_n": len(high_t_wins_w),
                "high_t_med_w": float(np.median(high_t_wins_w)) if high_t_wins_w else float("nan"),
                "low_t_med_snd": float(np.median(low_t_wins_snd)) if low_t_wins_snd else float("nan"),
                "high_t_med_snd": float(np.median(high_t_wins_snd)) if high_t_wins_snd else float("nan"),
                "low_t_med_bend": float(np.median(low_t_wins_bend)) if low_t_wins_bend else float("nan"),
                "high_t_med_bend": float(np.median(high_t_wins_bend)) if high_t_wins_bend else float("nan"),
            }
        )

    oracle_tsv = out_dir / "summary_local_oracle.tsv"
    ocols = [
        "chart", "n_samples", "n_reaches", "n_scales", "default_mean",
        "best_global_scale", "best_global_mean", "reach_oracle_mean", "sample_oracle_mean",
        "oracle_gain_pct", "bad_reaches", "bad_movable_10pct", "bad_movable_25pct",
        "low_t_n", "low_t_med_w", "high_t_n", "high_t_med_w",
        "low_t_med_snd", "high_t_med_snd", "low_t_med_bend", "high_t_med_bend",
    ]
    with oracle_tsv.open("w") as f:
        f.write("\t".join(ocols) + "\n")
        for r in oracle_rows:
            f.write("\t".join(str(r.get(c, "")) for c in ocols) + "\n")

    return rows, oracle_rows


def summarize_crossband(runs_dir: Path, out_dir: Path):
    xb_dir = runs_dir / "crossband"
    rows = []
    if xb_dir.exists():
        for log_path in sorted(xb_dir.glob("*.log")):
            wall, rss = parse_time_log(log_path)
            if wall is None:
                continue
            stem = log_path.name[: -len(".log")]
            if "." not in stem:
                continue
            pair, variant = stem.split(".", 1)
            out_path = xb_dir / f"{stem}.out"
            text = (out_path.read_text(errors="replace") if out_path.exists() else "") + "\n" + log_path.read_text(errors="replace")

            rec: Dict[str, object] = {
                "pair": pair,
                "variant": variant,
                "recon_mean": float("nan"),
                "ref_mean": float("nan"),
                "b5_rmse": float("nan"),
                "b5_p95_over": float("nan"),
                "free_nodes": 0,
                "br_clamp": 0,
                "depare_clamp": 0,
                "wall_s": wall,
                "rss_kb": rss or 0,
            }
            for line in text.splitlines():
                if line.startswith("XB tension "):
                    for key, col in [("free", "free_nodes"), ("br_clamp", "br_clamp"), ("depare_clamp", "depare_clamp")]:
                        m = re.search(rf"{key}=(\d+)", line)
                        if m:
                            rec[col] = int(m.group(1))
                elif line.startswith("XB snd_bracketed ") or line.startswith("XB snd "):
                    m_rmse = re.search(r"rmse=([0-9.]+)", line)
                    m_over = re.search(r"p95_over=([0-9.]+)", line)
                    if m_rmse and math.isnan(float(rec["b5_rmse"])):
                        rec["b5_rmse"] = float(m_rmse.group(1))
                    if m_over and math.isnan(float(rec["b5_p95_over"])):
                        rec["b5_p95_over"] = float(m_over.group(1))
                elif line.startswith("XB holdout "):
                    m_rec = re.search(r"recon_br_mean=([0-9.]+)", line)
                    m_ref = re.search(r"ref_br_mean=([0-9.]+)", line)
                    if m_rec:
                        rec["recon_mean"] = float(m_rec.group(1))
                    if m_ref:
                        rec["ref_mean"] = float(m_ref.group(1))
            rows.append(rec)

    tsv_path = out_dir / "summary_crossband.tsv"
    cols = ["pair", "variant", "recon_mean", "ref_mean", "b5_rmse", "b5_p95_over", "free_nodes", "br_clamp", "depare_clamp", "wall_s", "rss_kb"]
    with tsv_path.open("w") as f:
        f.write("\t".join(cols) + "\n")
        for r in rows:
            f.write("\t".join(str(r.get(c, "")) for c in cols) + "\n")
    return rows


def render_markdown_tables(probe_rows, oracle_rows, xb_rows) -> str:
    lines: List[str] = []
    lines.append("### Table 1 — Per-Sample Hidden-Isobath & Terrain Strata (`summary_probe.tsv`)")
    lines.append("")
    if not probe_rows:
        lines.append("_No completed probe runs yet._")
    else:
        lines.append("| Chart | Variant | recon (m) | ref (m) | p95 (m) | comps/tiny | turn° | narrow | wide | snd_near | snd_far | straight | curved | wall (s) |")
        lines.append("|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
        for r in probe_rows:
            lines.append(
                f"| {r['chart']} | {r['variant']} | {fmt(r.get('recon_mean'))} | {fmt(r.get('ref_mean'))} | {fmt(r.get('ref_p95'))} "
                f"| {r.get('comps', -1)}/{r.get('tiny', -1)} | {fmt(r.get('turn_deg'))} | {fmt(r.get('narrow'))} | {fmt(r.get('wide'))} "
                f"| {fmt(r.get('snd_near'))} | {fmt(r.get('snd_far'))} | {fmt(r.get('straight'))} | {fmt(r.get('curved'))} | {fmt(r.get('wall_s'))} |"
            )
    lines.append("")
    lines.append("### Table 2 — Local 1 km Reach Movability & Spatially-Varying Tension Oracle (`summary_local_oracle.tsv`)")
    lines.append("")
    if not oracle_rows:
        lines.append("_Need at least 2 completed `tension_s*` scales per chart._")
    else:
        lines.append("| Chart | Scales | Default (m) | Best Global (scale, m) | 1km Reach Oracle (m) | Oracle Gain (%) | Bad Reaches (≥10% / ≥25% movable) | Low-T med W / High-T med W |")
        lines.append("|---|---:|---:|---:|---:|---:|---:|---:|")
        for r in oracle_rows:
            lines.append(
                f"| {r['chart']} | {r['n_scales']} | {fmt(r['default_mean'])} "
                f"| s={r['best_global_scale']} ({fmt(r['best_global_mean'])}) | {fmt(r['reach_oracle_mean'])} "
                f"| {fmt(r['oracle_gain_pct'])}% | {r['bad_reaches']} ({r['bad_movable_10pct']} / {r['bad_movable_25pct']}) "
                f"| {fmt(r['low_t_med_w'], 0)}m / {fmt(r['high_t_med_w'], 0)}m |"
            )
    lines.append("")
    lines.append("### Table 3 — Cross-Band 2-Axis Corpus (`summary_crossband.tsv`)")
    lines.append("")
    if not xb_rows:
        lines.append("_No completed crossband runs yet._")
    else:
        lines.append("| Pair | Variant | recon (m) | ref (m) | B5 RMSE (m) | B5 p95_over (m) | free | br_clamp | depare_clamp | wall (s) |")
        lines.append("|---|---|---:|---:|---:|---:|---:|---:|---:|---:|")
        for r in xb_rows:
            lines.append(
                f"| {r['pair']} | {r['variant']} | {fmt(r['recon_mean'])} | {fmt(r['ref_mean'])} "
                f"| {fmt(r['b5_rmse'], 2)} | {fmt(r['b5_p95_over'], 2)} | {r['free_nodes']} | {r['br_clamp']} | {r['depare_clamp']} | {fmt(r['wall_s'])} |"
            )
    return "\n".join(lines)


def update_report(report_path: Path, block: str) -> None:
    if not report_path.exists():
        return
    text = report_path.read_text(errors="replace")
    start_tag = "<!-- BEGIN AUTO -->"
    end_tag = "<!-- END AUTO -->"
    if start_tag in text and end_tag in text:
        pre = text.split(start_tag, 1)[0]
        post = text.split(end_tag, 1)[1]
        report_path.write_text(f"{pre}{start_tag}\n{block}\n{end_tag}{post}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=Path, required=True)
    ap.add_argument("--out-dir", type=Path, required=True)
    ap.add_argument("--report", type=Path, default=None)
    args = ap.parse_args()

    probe_rows, oracle_rows = summarize_probes(args.runs, args.out_dir)
    xb_rows = summarize_crossband(args.runs, args.out_dir)
    if args.report is not None:
        update_report(args.report, render_markdown_tables(probe_rows, oracle_rows, xb_rows))


if __name__ == "__main__":
    main()
