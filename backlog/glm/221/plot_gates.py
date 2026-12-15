#!/usr/bin/env python3
"""#221 gate PNGs: truth vs nominal family fields per active class, for three scenes."""
from __future__ import annotations

from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

from compat import CLASSES  # noqa: E402
from features import parse_chart  # noqa: E402
from run_sweep import ALL_CELLS, PLOT_CELLS, PLOT_SCENES, resolve_params  # noqa: E402


def draw_chart(ax, geom):
    lines = []
    for _lvl, segs in geom["contours"]:
        lines.extend(segs)
    if lines:
        ax.add_collection(LineCollection(lines, colors="black", linewidths=0.45, alpha=0.75))
    for _name, pts in geom["walls"]:
        if len(pts) >= 2:
            xs = [p[0] for p in pts]
            ys = [p[1] for p in pts]
            ax.plot(xs, ys, color="magenta", linewidth=1.2, alpha=0.9)
    for a, b in geom["land_segs"]:
        ax.plot([a[0], b[0]], [a[1], b[1]], color="saddlebrown", linewidth=0.7, alpha=0.7)


def make_gates(out_dir, runner, results):
    out_root = Path(out_dir).resolve()
    cwd = Path.cwd().resolve()
    geom_cache = {}
    paths = []
    for scene in PLOT_SCENES:
        if scene not in runner.scene_feats:
            continue
        feat = runner.scene_feats[scene]
        truth = runner.truths[scene]
        tc = runner.tcache[scene]
        active = tc.active
        chart_path = runner.fixtures / f"{scene}.chart"
        if scene not in geom_cache:
            geom_cache[scene] = parse_chart(chart_path)
        geom = geom_cache[scene]
        nx, ny = feat["nx"], feat["ny"]
        ext = [0.0, (nx - 1) * float(feat["dx"]), 0.0, (ny - 1) * float(feat["dy"])]
        scene_dir = out_root / scene
        scene_dir.mkdir(parents=True, exist_ok=True)
        for fam in ("A", "B", "C", "D", "E"):
            for cid in PLOT_CELLS[fam]:
                if cid not in results["scenes"][scene]:
                    continue
                cell = next(c for c in ALL_CELLS if c["id"] == cid)
                params = resolve_params(cell, feat)
                fields = runner.cand_mod[fam].run(runner.guarded[scene], params)
                entry = results["scenes"][scene][cid]
                ncols = max(1, len(active))
                fig, axes = plt.subplots(2, ncols, figsize=(3.1 * ncols, 5.4), squeeze=False)
                for c_idx, c in enumerate(active):
                    ax = axes[0][c_idx]
                    ax.imshow(truth[c], origin="lower", extent=ext, cmap="viridis", vmin=0.0, vmax=1.0, aspect="equal")
                    draw_chart(ax, geom)
                    ax.set_title(f"TRUTH {c}", fontsize=8)
                    ax.tick_params(labelsize=6)
                    ax2 = axes[1][c_idx]
                    u = np.clip(fields[c], 0.0, 1.0)
                    ax2.imshow(u, origin="lower", extent=ext, cmap="viridis", vmin=0.0, vmax=1.0, aspect="equal")
                    draw_chart(ax2, geom)
                    m = entry["classes"][c]
                    ax2.set_title(f"{c} IoU={m['iou05']:.2f} c={m['comp05']}", fontsize=8)
                    ax2.tick_params(labelsize=6)
                fig.suptitle(f"{scene} — {cid}", fontsize=9)
                fig.tight_layout(rect=[0, 0, 1, 0.96])
                p = scene_dir / f"{cid}.png"
                fig.savefig(p, dpi=90, metadata={"Software": "leadline-221"})
                plt.close(fig)
                paths.append(str(p.relative_to(cwd)))
    return paths
