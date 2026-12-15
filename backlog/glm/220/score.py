#!/usr/bin/env python3
"""#220 scoring harness: per-class soft IoU / precision / recall, connected-component fragmentation,
boundary transition width, continuity across chart-sounding gaps, and runtime.

Reads chart-only feature TSVs (regions_bench) and truth membership fixtures; writes deterministic
summary.tsv (no wall-clock in it) and separate timing.tsv. Candidate palette is candidates.REGISTRY.
"""
from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from candidates import REGISTRY, build_candidates  # noqa: E402
from common import gaussian_blur  # noqa: E402
from common import CLASSES, DX, FIXTURES, NX, NY, SCENES, load_features, load_truth, sounding_gap_mask  # noqa: E402

LEVELS = (0.2, 0.5, 0.8)


def connected_components(mask, truth_mask):
    ny, nx = mask.shape
    seen = np.zeros_like(mask, dtype=bool)
    comps = []
    for j in range(ny):
        for i in range(nx):
            if not mask[j, i] or seen[j, i]:
                continue
            stack = [(j, i)]
            seen[j, i] = True
            size = 0
            overlap = 0
            while stack:
                cj, ci = stack.pop()
                size += 1
                if truth_mask[cj, ci]:
                    overlap += 1
                for dj, di in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nj, ni = cj + dj, ci + di
                    if 0 <= nj < ny and 0 <= ni < nx and mask[nj, ni] and not seen[nj, ni]:
                        seen[nj, ni] = True
                        stack.append((nj, ni))
            comps.append((size, overlap))
    return comps


def boundary_transition_width_m(p):
    band = (p > 0.1) & (p < 0.9)
    mask = p >= 0.5
    edges = 0
    edges += int(np.sum(mask[:, 1:] != mask[:, :-1]))
    edges += int(np.sum(mask[1:, :] != mask[:-1, :]))
    band_area = int(np.sum(band))
    if edges == 0:
        return 0.0 if band_area == 0 else float("nan")
    return (band_area / edges) * DX


def class_metrics(p, t, gap):
    p = np.clip(np.nan_to_num(p, nan=0.0), 0.0, 1.0)
    t = np.clip(np.nan_to_num(t, nan=0.0), 0.0, 1.0)
    inter = float(np.sum(np.minimum(p, t)))
    union = float(np.sum(np.maximum(p, t)))
    psum = float(np.sum(p))
    tsum = float(np.sum(t))
    iou = inter / union if union > 1e-9 else 0.0
    precision = inter / psum if psum > 1e-9 else 0.0
    recall = inter / tsum if tsum > 1e-9 else 0.0
    tmask = t >= 0.5
    comp_counts = []
    largest_frac = 0.0
    islands = 0
    largest_island = 0
    for lv in LEVELS:
        mask = p >= lv
        comps = connected_components(mask, tmask)
        comp_counts.append(len(comps))
        if lv == 0.5:
            total = sum(c for c, _ in comps)
            largest_frac = max((c for c, _ in comps), default=0) / total if total > 0 else 0.0
            for size, overlap in comps:
                if overlap < 0.1 * size:
                    islands += 1
                    largest_island = max(largest_island, size)
    width = boundary_transition_width_m(p)
    tg = float(np.sum(t[gap]))
    gap_recall = float(np.sum(np.minimum(p, t)[gap]) / tg) if tg > 0.5 else float("nan")
    return {
        "iou": iou,
        "precision": precision,
        "recall": recall,
        "comp02": comp_counts[0],
        "comp05": comp_counts[1],
        "comp08": comp_counts[2],
        "largest_frac05": largest_frac,
        "islands05": islands,
        "largest_island05": largest_island,
        "width_m": width,
        "gap_recall": gap_recall,
    }


def fmt(v):
    if isinstance(v, (int, np.integer)):
        return str(int(v))
    if not np.isfinite(v):
        return "nan"
    return f"{float(v):.6f}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--features-dir", default="data-local/regions220")
    ap.add_argument("--summary", default="backlog/glm/220/summary.tsv")
    ap.add_argument("--timing", default="backlog/glm/220/timing.tsv")
    ap.add_argument("--fixtures", default=str(FIXTURES))
    ap.add_argument("--scenes", default="")
    args = ap.parse_args()
    fdir = Path(args.features_dir)
    fixtures = Path(args.fixtures)
    scenes = [s for s in SCENES if not args.scenes or s in args.scenes.split(",")]
    cols = [
        "scene",
        "candidate",
        "class",
        "truth_sum",
        "iou",
        "precision",
        "recall",
        "comp02",
        "comp05",
        "comp08",
        "largest_frac05",
        "islands05",
        "largest_island05",
        "width_m",
        "gap_recall",
    ]
    rows = []
    timing_rows = []
    for scene in scenes:
        feat = load_features(fdir / f"{scene}.tsv")
        truth = load_truth(scene, fixtures)
        gap = sounding_gap_mask(scene, 150.0, fixtures)
        active = [c for c in CLASSES if float(np.sum(truth[c])) > 0.05]
        t0 = time.perf_counter()
        cands = build_candidates(feat)
        # metric calibration only (truth-derived; NOT a chart candidate):
        calib = {"calib_truth": {c: truth[c] for c in CLASSES}}
        calib["calib_truth_blur"] = {
            c: np.clip(gaussian_blur(truth[c], 1.2), 0.0, 1.0) for c in CLASSES
        }
        cands = {**cands, **calib}
        total_t = time.perf_counter() - t0
        timing_rows.append((scene, "__all_candidates__", total_t))
        for name, fields in cands.items():
            for cls in active:
                m = class_metrics(fields[cls], truth[cls], gap)
                rows.append(
                    [
                        scene,
                        name,
                        cls,
                        float(np.sum(truth[cls])),
                        m["iou"],
                        m["precision"],
                        m["recall"],
                        m["comp02"],
                        m["comp05"],
                        m["comp08"],
                        m["largest_frac05"],
                        m["islands05"],
                        m["largest_island05"],
                        m["width_m"],
                        m["gap_recall"],
                    ]
                )
    out = Path(args.summary)
    with open(out, "w") as f:
        f.write("\t".join(cols) + "\n")
        for r in rows:
            f.write("\t".join(fmt(v) if i >= 3 else str(v) for i, v in enumerate(r)) + "\n")
    tout = Path(args.timing)
    with open(tout, "w") as f:
        f.write("scene\tstage\tseconds\n")
        for scene, stage, sec in timing_rows:
            f.write(f"{scene}\t{stage}\t{sec:.4f}\n")
    print(f"wrote {out} ({len(rows)} rows), {tout}")


if __name__ == "__main__":
    main()
