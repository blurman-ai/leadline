#!/usr/bin/env python3
"""Summarize the #152 naive-vs-greedy crossband corpus logs."""
import math
import re
import sys
from pathlib import Path

out = Path(sys.argv[1])
pairs = [
    "JP34NC8G__JP54NC8H", "JP34NC8G__JP54NC8J",
    "GR3CFQQK__GR5QQK01", "GR3CFQQK__GR5QQK08",
    "GR4APP12__GR5V6K02", "GR4APP12__GR5V6K03",
    "NO3B1208__NO5D1211", "NO3B1208__NO5D1311", "NO3B1208__NO5E1209",
    "AU439145__AU5CPT01", "AU439145__AU5HAS01", "AU439145__AU5HIN01",
    "US3EC08M__US5BALAD", "US3EC08M__US5BALAE", "US3EC08M__US5BALAF",
]

def text(pair, variant):
    p = out / f"{pair}.{variant}.txt"
    return p.read_text(errors="replace") if p.exists() else ""

def grab(pat, s, cast=float, default=None):
    m = re.search(pat, s)
    return cast(m.group(1)) if m else default

def snd(pair, variant, field):
    patterns = {
        "mean_abs": r"XB snd n=\d+ in_hull=\d+ mean_abs=([\d.]+)",
        "rmse": r"XB snd n=\d+ in_hull=\d+ mean_abs=[\d.]+ rmse=([\d.]+)",
        "p95_over": r"XB snd n=\d+ in_hull=\d+ mean_abs=[\d.]+ rmse=[\d.]+ p95_abs=[\d.]+ p95_over=([\d.]+)",
        "max_over": r"XB snd n=\d+ in_hull=\d+ mean_abs=[\d.]+ rmse=[\d.]+ p95_abs=[\d.]+ p95_over=[\d.]+ max_over=([\d.]+)",
    }
    return grab(patterns[field], text(pair, variant))


def rmse(pair, variant):
    return snd(pair, variant, "rmse")

def iso_mean(pair, variant):
    vals = [float(x) for x in re.findall(r"XB iso_dev .*truth_to_recon n=\d+ mean=([\d.]+)", text(pair, variant))]
    return sum(vals) / len(vals) if vals else None

def wall(pair, variant):
    return grab(r"TIME wall=([\d.]+)", text(pair, variant))

def gstat(pair, name, cast=int):
    s = text(pair, "greedy")
    m = re.search(name + r"=([\d.]+)", s)
    return cast(m.group(1)) if m else None

print("pair\tnaive\tgreedy\tratio\tnaive_mean_abs\tgreedy_mean_abs\tnaive_p95_over\tgreedy_p95_over\tnaive_max_over\tgreedy_max_over\tnaive_iso\tgreedy_iso\tkept\trejected\tinvalid\tbracket\torig_moved\tinverted\ttopo\twall_naive\twall_greedy")
ratios = []
worst = (0.0, None, None, None)
for pair in pairs:
    n = rmse(pair, "naive")
    g = rmse(pair, "greedy")
    ratio = g / n if n and g else None
    if ratio:
        ratios.append(ratio)
        if ratio > worst[0]:
            worst = (ratio, pair, n, g)
    ni = iso_mean(pair, "naive")
    gi = iso_mean(pair, "greedy")
    row = [
        pair,
        f"{n:.3f}" if n else "NA",
        f"{g:.3f}" if g else "NA",
        f"{ratio:.4f}" if ratio else "NA",
        f"{snd(pair, 'naive', 'mean_abs'):.3f}" if snd(pair, "naive", "mean_abs") is not None else "NA",
        f"{snd(pair, 'greedy', 'mean_abs'):.3f}" if snd(pair, "greedy", "mean_abs") is not None else "NA",
        f"{snd(pair, 'naive', 'p95_over'):.3f}" if snd(pair, "naive", "p95_over") is not None else "NA",
        f"{snd(pair, 'greedy', 'p95_over'):.3f}" if snd(pair, "greedy", "p95_over") is not None else "NA",
        f"{snd(pair, 'naive', 'max_over'):.3f}" if snd(pair, "naive", "max_over") is not None else "NA",
        f"{snd(pair, 'greedy', 'max_over'):.3f}" if snd(pair, "greedy", "max_over") is not None else "NA",
        f"{ni:.3f}" if ni else "NA",
        f"{gi:.3f}" if gi else "NA",
        str(gstat(pair, "kept") or 0),
        str(gstat(pair, "rejected") or 0),
        str(gstat(pair, "invalid") or 0),
        str(gstat(pair, "bracket_viol") or 0),
        str(gstat(pair, "orig_moved") or 0),
        str(gstat(pair, "inverted") or 0),
        str(gstat(pair, "topo_viol") or 0),
        f"{wall(pair, 'naive'):.1f}" if wall(pair, "naive") else "NA",
        f"{wall(pair, 'greedy'):.1f}" if wall(pair, "greedy") else "NA",
    ]
    print("\t".join(row))
if ratios:
    geomean = math.exp(sum(math.log(x) for x in ratios) / len(ratios))
    print(f"# geomean_ratio={geomean:.4f} worst_ratio={worst[0]:.4f} worst_pair={worst[1]} naive={worst[2]:.3f} greedy={worst[3]:.3f} cells={len(ratios)}")
