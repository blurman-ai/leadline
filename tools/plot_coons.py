#!/usr/bin/env python3
"""COONS gate (043 spike): bilinear Coons patch vs naive P1 vs Clough-Tocher against held-out truth.

Plotting only — reads coons_gate stdout (grids + per-region RMSE), draws:
  Row 1: truth depth | |P1 − truth| | |Coons − truth| | |CT − truth|  (error panels share a scale).
  Row 2: per-region RMSE bars (P1 vs Coons vs CT).

All logic (truth sampling, surface eval, RMSE) is in C++ coons_gate; this only draws.

Usage:  ./build/release/coons_gate >/tmp/c.txt 2>/dev/null
        plot_coons.py /tmp/c.txt gates/coons_spike.png
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402


def parse(path):
    grids = {}
    headers = []
    metrics = []
    pending = []
    with open(path) as fh:
        lines = fh.readlines()
    i = 0
    while i < len(lines):
        ln = lines[i]
        if ln.startswith("# GRID"):
            p = ln.split()
            tag = p[2]
            nx, ny = int(p[3]), int(p[4])
            x0, y0, dx, dy = (float(v) for v in p[5:9])
            headers.append((tag, nx, ny, [x0, x0 + (nx - 1) * dx, y0, y0 + (ny - 1) * dy]))
        elif ln.startswith("# METRICS"):
            i += 1
            while i < len(lines) and not lines[i].startswith("#") and lines[i].strip():
                metrics.append(lines[i].split())
                i += 1
            continue
        elif ln.strip() and not ln.startswith("#"):
            pending.append(ln)
        i += 1
    for (tag, nx, ny, ext), row in zip(headers, pending):
        arr = np.array([float(v) for v in row.split()]).reshape(ny, nx)
        grids[tag] = (arr, ext)
    return grids, metrics


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "/tmp/c.txt"
    out = sys.argv[2] if len(sys.argv) > 2 else "gates/coons_spike.png"
    grids, metrics = parse(src)

    truth, ext = grids["truth"]
    eP1 = grids["err_p1"][0]
    eCo = grids["err_coons"][0]
    eCt = grids["err_ct"][0]
    emax = np.nanpercentile(np.concatenate([eP1.ravel(), eCo.ravel(), eCt.ravel()]), 99)

    fig, ax = plt.subplots(2, 4, figsize=(18, 9))
    for a in ax[1, 1:]:
        a.remove()

    im0 = ax[0, 0].imshow(truth, origin="lower", extent=ext, cmap="viridis_r")
    ax[0, 0].set_title("truth depth (m)")
    fig.colorbar(im0, ax=ax[0, 0], fraction=0.046)

    for a, (e, name) in zip(ax[0, 1:], [(eP1, "|P1 − truth|"), (eCo, "|Coons − truth|"), (eCt, "|CT − truth|")]):
        im = a.imshow(e, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax)
        a.set_title(name + " (m)")
        fig.colorbar(im, ax=a, fraction=0.046)

    # RMSE bars
    rows = [m for m in metrics if m[0] != "global"]
    regions = [m[0] for m in rows]
    p1 = [float(m[2]) for m in rows]
    co = [float(m[3]) for m in rows]
    ct = [float(m[4]) for m in rows]
    x = np.arange(len(regions))
    w = 0.27
    axb = ax[1, 0]
    axb.bar(x - w, p1, w, label="P1 (naive)", color="#4477aa")
    axb.bar(x, co, w, label="Coons", color="#ee6677")
    axb.bar(x + w, ct, w, label="Clough-Tocher", color="#228833")
    axb.set_xticks(x)
    axb.set_xticklabels(regions)
    axb.set_ylabel("RMSE vs truth (m)")
    axb.set_title("per-region RMSE — Coons does NOT beat P1 (spike negative)")
    axb.legend()

    g = next((m for m in metrics if m[0] == "global"), None)
    if g:
        fig.suptitle(
            f"Coons spike (043): global RMSE  P1={float(g[2]):.4f}  Coons={float(g[3]):.4f}  CT={float(g[4]):.4f} m",
            fontsize=13,
        )
    fig.tight_layout(rect=[0, 0, 1, 0.97])
    fig.savefig(out, dpi=110)
    print("wrote", out)


if __name__ == "__main__":
    main()
