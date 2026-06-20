#!/usr/bin/env python3
"""Stage-4 HONEST gate: geomorphology does NOT beat naive P1 — and we show it.
Plotting only — reads exported grids + metrics, draws.

Row 1: truth | naive (P1) | geomorph (aniso MLS) depth — all look alike.
Row 2: |naive−truth| | |geomorph−truth| (shared error scale — geomorph is visibly HOTTER) |
       confidence (low in wide inter-contour gaps, the §0.5 uncertainty signal).
Row 3: per-region RMSE bar chart, naive vs geomorph — geomorph bars are HIGHER (worse).

Usage: plot_stage4_gate.py <stage4_dir> <out.png>
  <stage4_dir> holds truth/naive/geomorph/confidence.grid + metrics.txt (from `leadline stage4`).
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402


def read_grid(path):
    t = open(path).read().split()
    nx, ny = int(t[0]), int(t[1])
    x0, y0, dx, dy = (float(v) for v in t[2:6])
    vals = np.array([float(v) for v in t[6:6 + nx * ny]]).reshape(ny, nx)
    return vals, [x0, x0 + (nx - 1) * dx, y0, y0 + (ny - 1) * dy]


def read_metrics(path):
    rows = []
    for line in open(path):
        if line.startswith("#") or not line.split():
            continue
        p = line.split()
        rows.append((p[0], int(p[1]), float(p[2]), float(p[3]), float(p[4])))
    return rows


def depth_panel(ax, field, extent, vmin, vmax, title):
    im = ax.imshow(field, origin="lower", extent=extent, cmap="viridis_r", vmin=vmin, vmax=vmax, aspect="equal")
    ax.set_title(title)
    return im


def main():
    d, out = sys.argv[1], sys.argv[2]
    truth, ext = read_grid(f"{d}/truth.grid")
    naive, _ = read_grid(f"{d}/naive.grid")
    geo, _ = read_grid(f"{d}/geomorph.grid")
    conf, _ = read_grid(f"{d}/confidence.grid")
    metrics = read_metrics(f"{d}/metrics.txt")

    en = np.abs(naive - truth)
    eg = np.abs(geo - truth)
    vmin, vmax = float(truth.min()), float(truth.max())
    emax = float(np.percentile(np.concatenate([en.ravel(), eg.ravel()]), 99.0))

    fig = plt.figure(figsize=(15, 14))
    gs = fig.add_gridspec(3, 3, height_ratios=[1, 1, 0.8], hspace=0.28, wspace=0.18)

    di = depth_panel(fig.add_subplot(gs[0, 0]), truth, ext, vmin, vmax, "TRUTH (held-out)")
    depth_panel(fig.add_subplot(gs[0, 1]), naive, ext, vmin, vmax, "NAIVE  P1 (Stage 3)")
    depth_panel(fig.add_subplot(gs[0, 2]), geo, ext, vmin, vmax, "GEOMORPH  aniso MLS")
    fig.colorbar(di, ax=fig.axes[0:3], shrink=0.7, label="depth, m", location="right")

    axn = fig.add_subplot(gs[1, 0])
    axn.imshow(en, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax, aspect="equal")
    axn.set_title(f"|naive − truth|   RMSE shown below")
    axg = fig.add_subplot(gs[1, 1])
    ig = axg.imshow(eg, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax, aspect="equal")
    axg.set_title("|geomorph − truth|  ← visibly HOTTER (worse)")
    fig.colorbar(ig, ax=[axn, axg], shrink=0.7, label="|error|, m", location="right")
    axc = fig.add_subplot(gs[1, 2])
    ic = axc.imshow(conf, origin="lower", extent=ext, cmap="cividis", vmin=0, vmax=1, aspect="equal")
    axc.set_title("CONFIDENCE (low in wide gaps)")
    fig.colorbar(ic, ax=axc, shrink=0.7, label="confidence")

    axb = fig.add_subplot(gs[2, :])
    regs = [r[0] for r in metrics]
    x = np.arange(len(regs))
    axb.bar(x - 0.2, [r[2] for r in metrics], 0.4, label="naive P1", color="#2c7fb8")
    axb.bar(x + 0.2, [r[3] for r in metrics], 0.4, label="geomorph", color="#d95f0e")
    for i, r in enumerate(metrics):
        axb.annotate(f"{r[4]:+.0f}%", (i, max(r[2], r[3])), ha="center", va="bottom", fontsize=10)
    axb.set_xticks(x)
    axb.set_xticklabels([f"{r[0]}\n(n={r[1]})" for r in metrics])
    axb.set_ylabel("RMSE vs truth, m")
    axb.set_title("Per-region RMSE — geomorph is WORSE in every region (reduction % shown; negative = worse)")
    axb.legend()

    fig.suptitle("Stage 4 — HONEST result: geomorphology does NOT beat naive P1 on this seabed\n"
                 "(P1 on a Delaunay TIN is already near-optimal; advisory reconstruction, NOT navigational depth)",
                 fontsize=13)
    fig.savefig(out, dpi=120, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
