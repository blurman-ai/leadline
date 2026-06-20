#!/usr/bin/env python3
"""Stage-4 decisive diagnostic (answers the 'measured wrong?' suspicion): cross-channel profiles.
Plotting only. Top: hillshade of held-out truth (the seabed HAS a channel/bank/slope) with the
section lines. Bottom: depth vs x ACROSS the channel at three latitudes — truth / naive P1 /
geomorph. Shows whether 'smart' follows the channel shape better locally even if aggregate RMSE
does not. Usage: plot_stage4_profiles.py <stage4_dir> <out.png>
"""
import math
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.colors import LightSource  # noqa: E402


def rd(p):
    t = open(p).read().split()
    nx, ny = int(t[0]), int(t[1])
    x0, y0, dx, dy = (float(v) for v in t[2:6])
    v = np.array([float(z) for z in t[6:6 + nx * ny]]).reshape(ny, nx)
    return v, nx, ny, x0, y0, dx, dy


def axis_x(y):  # channel axis from seabed.cpp params
    return 520 + 120 * math.sin(0.0055 * y)


def main():
    d, out = sys.argv[1], sys.argv[2]
    tr, nx, ny, x0, y0, dx, dy = rd(f"{d}/truth.grid")
    na, *_ = rd(f"{d}/naive.grid")
    ge, *_ = rd(f"{d}/geomorph.grid")
    xs = x0 + np.arange(nx) * dx
    ys = y0 + np.arange(ny) * dy
    sections = [200, 400, 600]

    fig = plt.figure(figsize=(15, 8))
    gs = fig.add_gridspec(2, 3, height_ratios=[1.1, 1.0], hspace=0.32, wspace=0.25)

    axh = fig.add_subplot(gs[0, :])
    ls = LightSource(azdeg=315, altdeg=45)
    shade = ls.hillshade(tr, vert_exag=6, dx=dx, dy=dy)
    axh.imshow(shade, cmap="gray", origin="lower", extent=[x0, x0 + (nx - 1) * dx, y0, y0 + (ny - 1) * dy],
               aspect="equal")
    for yt in sections:
        axh.axhline(yt, color="#ff3030", lw=1.3, ls="--")
        axh.annotate(f"y={yt}", (20, yt + 8), color="#ff3030")
    axh.plot([axis_x(y) for y in ys], ys, color="#30a0ff", lw=1.2, label="channel axis")
    axh.set_title("Held-out TRUTH hillshade — channel (diagonal trough), bank, slope are all present")
    axh.set_xlabel("x, m")
    axh.set_ylabel("y, m")
    axh.legend(loc="upper right")

    for k, yt in enumerate(sections):
        j = int(round((yt - y0) / dy))
        c = axis_x(ys[j])
        band = (xs > c - 160) & (xs < c + 160)
        ax = fig.add_subplot(gs[1, k])
        ax.plot(xs[band], tr[j, band], color="black", lw=2.2, label="truth")
        ax.plot(xs[band], na[j, band], color="#2c7fb8", lw=1.6, label="naive P1")
        ax.plot(xs[band], ge[j, band], color="#d95f0e", lw=1.6, label="geomorph")
        ax.axvline(c, color="#30a0ff", lw=0.8, ls=":")
        ax.invert_yaxis()  # depth down
        ax.set_title(f"cross-channel @ y={yt}")
        ax.set_xlabel("x, m")
        if k == 0:
            ax.set_ylabel("depth, m (down)")
            ax.legend(fontsize=8)

    fig.suptitle("Stage 4 — cross-channel profiles: geomorph dips toward the thalweg better at the BOTTOM,\n"
                 "but overshoots on the FLANKS -> aggregate RMSE worse (the honest trade-off)", fontsize=12)
    fig.savefig(out, dpi=125, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
