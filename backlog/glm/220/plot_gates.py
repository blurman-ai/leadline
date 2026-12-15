#!/usr/bin/env python3
"""#220 gate PNGs: for every scene and candidate, truth vs soft field per active class with chart
contours overlaid. Paths: gates/regions220/<scene>/truth.png and <candidate>.png."""
from __future__ import annotations

import argparse
import csv
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))
from candidates import build_candidates  # noqa: E402
from chartplot import read_chart_geometry  # noqa: E402
from common import CLASSES, DX, DY, FIXTURES, NX, NY, ROOT, SCENES, X0, Y0, gaussian_blur, load_features, load_truth  # noqa: E402


def draw_chart(ax, geom):
    lines = []
    for _, segs in geom["contours"]:
        lines.extend(segs)
    if lines:
        ax.add_collection(LineCollection(lines, colors="black", linewidths=0.45, alpha=0.75))
    for kind, pts in geom["walls"]:
        if len(pts) >= 2:
            xs = [p[0] for p in pts]
            ys = [p[1] for p in pts]
            ax.plot(xs, ys, color="magenta", linewidth=1.2, alpha=0.9)
    for ring in geom["land"]:
        for a, b in ring:
            ax.plot([a[0], b[0]], [a[1], b[1]], color="saddlebrown", linewidth=0.8, alpha=0.8)


def extent():
    return [X0, X0 + (NX - 1) * DX, Y0, Y0 + (NY - 1) * DY]


def make_figure(scene, rows, geom, title, out_path):
    ncols = max(1, len(rows[0][1]))
    fig, axes = plt.subplots(len(rows), ncols, figsize=(3.1 * ncols, 2.65 * len(rows)), squeeze=False)
    for r, (label, maps) in enumerate(rows):
        for c, (cls, arr, metric) in enumerate(maps):
            ax = axes[r][c]
            im = ax.imshow(arr, origin="lower", extent=extent(), cmap="viridis", vmin=0.0, vmax=1.0, aspect="equal")
            draw_chart(ax, geom)
            ax.set_title(f"{label} {cls} {metric}".strip(), fontsize=8)
            ax.tick_params(labelsize=6)
            if r == 0:
                ax.set_xlabel("x (m)", fontsize=7)
            if c == 0:
                ax.set_ylabel("y (m)", fontsize=7)
    fig.suptitle(title, fontsize=9)
    fig.tight_layout(rect=[0, 0, 1, 0.97])
    fig.savefig(out_path, dpi=90, metadata={"Software": "leadline-220"})
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--features-dir", default="data-local/regions220")
    ap.add_argument("--summary", default="backlog/glm/220/summary.tsv")
    ap.add_argument("--out-dir", default="gates/regions220")
    ap.add_argument("--fixtures", default=str(FIXTURES))
    ap.add_argument("--scenes", default="")
    args = ap.parse_args()
    fdir = Path(args.features_dir)
    fixtures = Path(args.fixtures)
    out_root = Path(args.out_dir)
    scenes = [s for s in SCENES if not args.scenes or s in args.scenes.split(",")]
    metrics = {}
    with open(args.summary) as f:
        for row in csv.DictReader(f, delimiter="\t"):
            metrics[(row["scene"], row["candidate"], row["class"])] = row
    for scene in scenes:
        feat = load_features(fdir / f"{scene}.tsv")
        truth = load_truth(scene, fixtures)
        geom = read_chart_geometry(fixtures / f"{scene}.chart")
        active = [c for c in CLASSES if float(np.sum(truth[c])) > 0.05]
        scene_dir = out_root / scene
        scene_dir.mkdir(parents=True, exist_ok=True)
        truth_maps = [(c, truth[c], "") for c in active]
        make_figure(scene, [("TRUTH", truth_maps)], geom, f"{scene}: truth memberships + chart contours", scene_dir / "truth.png")
        cands = build_candidates(feat)
        cands["calib_truth_blur"] = {c: np.clip(gaussian_blur(truth[c], 1.2), 0.0, 1.0) for c in CLASSES}
        for name, fields in cands.items():
            top = []
            bottom = []
            for c in active:
                m = metrics.get((scene, name, c))
                tag = f"IoU={float(m['iou']):.2f} c={m['comp05']}" if m else ""
                top.append((c, truth[c], ""))
                bottom.append((c, fields[c], tag))
            make_figure(scene, [("TRUTH", top), (name, bottom)], geom, f"{scene} — {name}", scene_dir / f"{name}.png")
        # one summary truth/composite is not needed; per-candidate panels show contours over fields
    print(f"wrote gate PNGs under {out_root}")


if __name__ == "__main__":
    main()
