#!/usr/bin/env python3
"""HEADLINE gate (033/038/069): does Stage-4 geomorph beat naive P1 in accuracy vs held-out truth?

Plotting only — reads headline_gate stdout (grids + per-region metrics), draws:
  Row 1: truth depth | |naive − truth| | |geomorph − truth|  (error panels share a scale —
         geomorph is COOLER where it wins, i.e. in the channel and over the bank).
  Row 2: per-region RMSE bars (naive vs geomorph) + reduction% annotations.

Logic (truth sampling, surface eval, metrics) is all in C++ headline_gate; this only draws.

Usage:  ./build/release/headline_gate >/tmp/h.txt 2>/dev/null
        plot_headline.py /tmp/h.txt gates/headline_analytic.png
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
            while i < len(lines) and not lines[i].startswith("#"):
                q = lines[i].split()
                if q:
                    metrics.append((q[0], int(q[1]), float(q[2]), float(q[3]), float(q[6])))
                i += 1
            continue
        elif not ln.startswith("#") and ln.strip():
            pending.append([float(v) for v in ln.split()])
        i += 1
    for (tag, nx, ny, ext), row in zip(headers, pending):
        grids[tag] = (np.array(row).reshape(ny, nx), ext)
    return grids, metrics


def err_panel(ax, field, ext, vmax, title):
    im = ax.imshow(np.abs(field), origin="lower", extent=ext, cmap="magma", vmin=0, vmax=vmax, aspect="equal")
    ax.set_title(title)
    return im


def main():
    src, out = sys.argv[1], sys.argv[2]
    grids, metrics = parse(src)
    truth, ext = grids["truth"]
    en, _ = grids["naive_err"]
    eg, _ = grids["geomorph_err"]
    emax = float(np.nanpercentile(np.abs(np.concatenate([en.ravel(), eg.ravel()])), 99.0))

    fig = plt.figure(figsize=(15, 11))
    gs = fig.add_gridspec(2, 3, height_ratios=[1, 0.7], hspace=0.25, wspace=0.18)

    axt = fig.add_subplot(gs[0, 0])
    it = axt.imshow(truth, origin="lower", extent=ext, cmap="viridis_r", aspect="equal")
    axt.set_title("TRUTH (held-out, dense)")
    fig.colorbar(it, ax=axt, shrink=0.7, label="depth, m")

    axn = err_panel(fig.add_subplot(gs[0, 1]), en, ext, emax, "|naive P1 − truth|")
    axg = err_panel(fig.add_subplot(gs[0, 2]), eg, ext, emax, "|geomorph − truth|  ← cooler in channel/bank")
    fig.colorbar(axg, ax=[fig.axes[2], fig.axes[3]], shrink=0.7, label="|error|, m", location="right")

    axb = fig.add_subplot(gs[1, :])
    glob = next(m for m in metrics if m[0] == "global")
    regs = [m for m in metrics if m[0] != "global"]
    x = np.arange(len(regs))
    axb.bar(x - 0.2, [m[2] for m in regs], 0.4, label="naive P1", color="#2c7fb8")
    axb.bar(x + 0.2, [m[3] for m in regs], 0.4, label="geomorph (Stage 4)", color="#d95f0e")
    for i, m in enumerate(regs):
        col = "green" if m[4] > 0 else "red"
        axb.annotate(f"{m[4]:+.0f}%", (i, max(m[2], m[3])), ha="center", va="bottom", fontsize=11, color=col)
    axb.set_xticks(x)
    axb.set_xticklabels([f"{m[0]}\n(n={m[1]})" for m in regs])
    axb.set_ylabel("RMSE vs truth, m")
    axb.set_title(f"Per-region RMSE — geomorph WINS in channel & bank; loses on smooth slope "
                  f"(global {glob[4]:+.1f}%)")
    axb.legend()

    fig.suptitle(f"Stage 4 HEADLINE — geomorph beats naive P1 where structure exists "
                 f"(channel {regs[0][4]:+.0f}%, bank {regs[1][4]:+.0f}%)\n"
                 f"advisory reconstruction, NOT navigational depth",
                 fontsize=13)
    fig.savefig(out, dpi=120, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
