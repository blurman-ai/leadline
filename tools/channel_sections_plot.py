"""Pictures of channel_sections.py: the section of every place and the place of the deepest part against the bend.

usage: channel_sections_plot.py OUT.png NAME.npz [NAME.npz ...]
"""
import os
import sys

import matplotlib
import numpy as np

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from channel_sections import BEND, X, merwade  # noqa: E402


def main():
    out, *paths = sys.argv[1:]
    fig, ax = plt.subplots(2, len(paths), figsize=(4.6 * len(paths), 8), layout="constrained", squeeze=False)
    for col, path in enumerate(paths):
        d = np.load(path)
        h, bend = d["h"], d["bend11"]
        a = ax[0, col]
        for m, color, text in ((bend < BEND, "#c2410c", "bends"), (bend >= BEND, "#0369a1", "straighter")):
            if m.sum() < 10:
                continue
            a.fill_between(X, *np.quantile(h[m], [0.25, 0.75], axis=0), color=color, alpha=0.15, lw=0)
            a.plot(X, np.median(h[m], axis=0), color=color, lw=2.5, label=f"{text}, {m.sum()} sections")
        a.plot([0, 0.5, 1], [0, 1, 0], color="#555", ls="--", lw=1.2, label="wedge, as the product")
        a.plot(X, 4 * X * (1 - X), color="#555", ls=":", lw=1.5, label="parabola")
        name = os.path.basename(path)[:-4]
        a.set(title=f"{name}: walls {d['level']:g} m, W {np.median(d['width']):.0f} m, {np.median(d['relief']):.1f} m deep",
              xlim=(0, 1), ylim=(1.02, 0), xlabel="share of the width; the outer bank is on the right")
        a.legend(fontsize=8, loc="upper center")
        a = ax[1, col]
        m = np.isfinite(bend) & (bend < 100)
        a.plot(bend[m], d["place"][m] - 0.5, ".", color="#94a3b8", ms=4)
        edges = np.array([1.5, 3, 5, 7, 10, 15, 25, 50, 100])
        for lo, hi in zip(edges[:-1], edges[1:]):
            k = m & (bend >= lo) & (bend < hi)
            if k.sum() >= 5:
                a.plot(np.sqrt(lo * hi), d["place"][k].mean() - 0.5, "s", color="#111", ms=7)
        r = np.geomspace(1.5, 100, 60)
        a.plot(r, 0.5 - merwade(r), color="#c2410c", lw=2, label="Merwade, scaled by W")
        a.axhline(0, color="#555", ls="--", lw=1.2)
        a.set(xscale="log", xlim=(1.5, 100), ylim=(-0.5, 0.5), xlabel="R/W (left: sharp bend)")
        a.legend(fontsize=8, loc="lower left")
    ax[0, 0].set_ylabel("share of the greatest depth: median, middle half")
    ax[1, 0].set_ylabel("deepest place from the middle, W; + = to the outer bank")
    fig.savefig(out, dpi=100)


if __name__ == "__main__":
    main()
