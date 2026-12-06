#!/usr/bin/env python3
"""Q4 diagnostic: top-N worst surviving 1 km reaches under `tension_s2.5`.

Reads completed probe dumps `runs/probe/{GR4APP12,US3EC08M}.tension_s*.txt` (+ `naive`)
and prints, per chart, the top-5 worst 1 km reaches (40 samples x 25 m, grouped per
reference component exactly like `summarize_tension_study.py`) with:

  - (x, y) centroid, refcomp, median width / snd / bend / u / end
  - mean hidden-isobath deviation under `naive` and each tensionScale
  - a root-cause classification:
      (a) tension-movable        — some other tensionScale cuts the reach mean by >= 10%
      (d) data-ambiguous         — wide strip (>= chart p75 width) with no nearby interior
                                   SOUNDG (median snd >= 0.5 * width): irreducible
      (c) non-linear / overshoot — signed cross-strip error flips sign within the reach
                                   (oscillation across the truth isobath)
      (b) directional / strike   — deviation is mostly ALONG the strip (median |along| >
                                   median |cross|): isotropic operator bleeds along the
                                   contour/channel strike
      mixed                      — none of the above signatures dominates

Read-only: never writes into runs/, only prints. Pure stdlib.
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path
from typing import Dict, List, Optional, Tuple

SCALES = [0.5, 1.0, 2.5, 5.0, 10.0]


def parse_probe(path: Path) -> List[Dict[str, float]]:
    """Return dir-1 (ref->recon) bracketed samples keyed like the summarizer expects."""
    samples: List[Dict[str, float]] = []
    with path.open("r", errors="replace") as f:
        for line in f:
            if not line.startswith("SAMPLE "):
                continue
            toks = line.split()[1:]
            row: Dict[str, str] = {}
            for i in range(0, len(toks) - 1, 2):
                row[toks[i]] = toks[i + 1]
            if row.get("dir") in ("1", "ref") and row.get("br") == "1":
                samples.append(
                    {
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
                        "refcomp": float(row["refcomp"]),
                    }
                )
    return samples


def load_variants(probe_dir: Path, chart: str) -> Dict[str, List[Dict[str, float]]]:
    variants: Dict[str, List[Dict[str, float]]] = {}
    for name in ["naive"] + [f"tension_s{s}" for s in SCALES]:
        p = probe_dir / f"{chart}.{name}.txt"
        if p.exists():
            variants[name] = parse_probe(p)
    return variants


def build_reaches(samples: List[Dict[str, float]]) -> List[List[Dict[str, float]]]:
    """Group consecutive samples into <=40-sample reaches, resetting on refcomp change."""
    reaches: List[List[Dict[str, float]]] = []
    cur_comp: Optional[float] = None
    cur: List[Dict[str, float]] = []
    for s in samples:
        if s["refcomp"] != cur_comp or len(cur) >= 40:
            if cur:
                reaches.append(cur)
            cur = [s]
            cur_comp = s["refcomp"]
        else:
            cur.append(s)
    if cur:
        reaches.append(cur)
    return reaches


def mean(vals: List[float]) -> float:
    return sum(vals) / len(vals) if vals else float("nan")


def med(vals: List[float]) -> float:
    v = sorted(vals)
    n = len(v)
    if not n:
        return float("nan")
    return v[n // 2] if n % 2 else 0.5 * (v[n // 2 - 1] + v[n // 2])


def classify(reach: List[Dict[str, float]], chart_p75_w: float,
             scale_means: Dict[float, float]) -> Tuple[str, str]:
    base = mean([s["dev"] for s in reach])
    gains = {s: (base - m) / base for s, m in scale_means.items() if s != 2.5 and not math.isnan(m)}
    best_gain_scale = min(gains, key=gains.get) if gains else None

    med_w = med([s["width"] for s in reach])
    med_snd = med([s["snd"] for s in reach])
    med_along = med([abs(s["along"]) for s in reach])
    med_cross = med([abs(s["cross"]) for s in reach])
    cross_big = [s["cross"] for s in reach if abs(s["cross"]) >= 5.0]
    if best_gain_scale is not None and gains[best_gain_scale] >= 0.10:
        return "a) tension-movable", f"s{best_gain_scale} cuts {100 * gains[best_gain_scale]:.0f}%"
    if med_w >= chart_p75_w and med_snd >= 0.5 * med_w:
        return "d) data-ambiguous", f"w={med_w:.0f}m snd={med_snd:.0f}m (no interior SOUNDG)"
    if any(c > 0 for c in cross_big) and any(c < 0 for c in cross_big):
        n_pos = sum(1 for c in cross_big if c > 0)
        n_neg = len(cross_big) - n_pos
        return "c) non-linear/overshoot", f"cross sign flips {n_pos}+/{n_neg}-"
    if med_along > med_cross:
        return "b) directional/strike", f"along~{med_along:.0f}m vs cross~{med_cross:.0f}m"
    return "mixed", "no dominant signature"


def inspect_chart(probe_dir: Path, chart: str, top_n: int) -> str:
    variants = load_variants(probe_dir, chart)
    if "tension_s2.5" not in variants:
        return f"## Chart {chart}\n\n_tension_s2.5 probe not available._\n"

    base = variants["tension_s2.5"]
    base_keys = {s["key"] for s in base}
    # Restrict every variant to samples shared with the s2.5 dump (same holdout geometry).
    shared: Dict[str, Dict[Tuple[float, float], Dict[str, float]]] = {}
    for name, samples in variants.items():
        shared[name] = {s["key"]: s for s in samples if s["key"] in base_keys}

    reaches = build_reaches(base)
    all_widths = sorted(s["width"] for s in base)
    p75_w = all_widths[int(0.75 * (len(all_widths) - 1))] if all_widths else float("nan")

    rows = []
    for reach in reaches:
        seen: set = set()
        keys = []
        for s in reach:
            if s["key"] not in seen:
                seen.add(s["key"])
                keys.append(s["key"])
        per_scale = {}
        for s_val in SCALES:
            name = f"tension_s{s_val}"
            vals = [shared[name][k]["dev"] for k in keys if k in shared.get(name, {})]
            per_scale[s_val] = mean(vals) if len(vals) == len(keys) else float("nan")
        base_mean = mean([s["dev"] for s in reach])
        rows.append(
            {
                "reach": reach,
                "base": base_mean,
                "naive": mean(
                    [shared["naive"][k]["dev"] for k in keys if k in shared.get("naive", {})]
                ) if "naive" in shared else float("nan"),
                "per_scale": per_scale,
            }
        )

    rows.sort(key=lambda r: r["base"], reverse=True)
    lines = [f"## Chart {chart} — top-{top_n} worst 1 km reaches under tension_s2.5", ""]
    header = (
        "| # | refcomp | centroid (x, y) m | width | snd | bend° | u | end | naive (m) "
        + " | ".join(f"s{s}" for s in SCALES)
        + " | best scale (gain) | class |"
    )
    lines += [header, "|---:|---:|---|---:|---:|---:|---:|---:|---:|" + "---:|" * len(SCALES) + "---|---|"]
    for i, r in enumerate(rows[:top_n], 1):
        reach = r["reach"]
        cx = mean([s["x"] for s in reach])
        cy = mean([s["y"] for s in reach])
        comp = int(reach[0]["refcomp"])
        med_w = med([s["width"] for s in reach])
        med_snd = med([s["snd"] for s in reach])
        med_bend = med([s["bend"] for s in reach])
        med_u = med([s["u"] for s in reach])
        med_end = med([s["end"] for s in reach])
        scale_cells = " | ".join(
            ("-" if math.isnan(r["per_scale"][s]) else f"{r['per_scale'][s]:.1f}") for s in SCALES
        )
        gains = {s: (r["base"] - m) / r["base"] for s, m in r["per_scale"].items() if s != 2.5 and not math.isnan(m)}
        real_gains = {s: g for s, g in gains.items() if g >= 0.02}
        if real_gains:
            best_s = min(real_gains, key=real_gains.get)
            best_txt = f"s{best_s} ({100 * gains[best_s]:+.0f}%)"
        else:
            best_txt = "-"
        cls, note = classify(reach, p75_w, r["per_scale"])
        lines.append(
            f"| {i} | {comp} | ({cx:.0f}, {cy:.0f}) | {med_w:.0f} | {med_snd:.0f} | {med_bend:.0f} "
            f"| {med_u:.2f} | {med_end:.0f} | {r['naive']:.1f} | {scale_cells} | {best_txt} | {cls}; {note} |"
        )
    lines.append("")
    lines.append(
        f"_Reach population: {len(reaches)} reaches, {len(base)} bracketed samples; "
        f"chart width p75 = {p75_w:.0f} m (used as the wide-strip threshold for class d)._"
    )
    return "\n".join(lines)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=Path, default=Path(__file__).resolve().parents[1] / "runs")
    ap.add_argument("--charts", default="GR4APP12,US3EC08M")
    ap.add_argument("--top", type=int, default=5)
    args = ap.parse_args()

    probe_dir = args.runs / "probe"
    for chart in [c.strip() for c in args.charts.split(",") if c.strip()]:
        print(inspect_chart(probe_dir, chart, args.top))
        print()


if __name__ == "__main__":
    main()
