#!/usr/bin/env python3
"""HEADLINE on a REAL NOAA ENC chart (069): does Stage-4 geomorph beat naive P1 vs held-out soundings?

Plotting only — reads headline_real stdout (SUMMARY + SCATTER of held-out points), draws:
  Left:  predicted depth vs held-out truth, naive P1 (blue) and geomorph (orange); the y=x line is
         perfect. Points hug the diagonal where the surface is accurate.
  Right: per-depth-band RMSE bars (naive vs geomorph) with reduction% — honest sign either way.

Truth here = soundings DROPPED from the pipeline input (deterministic k-fold split), NOT an
independent external DTM — cross-validation on the chart's own survey (limitation, see 069).
Logic (split, mesh, sampling, metrics) is all in C++ headline_real; this only draws.

Usage:  ./build/release/headline_real data/enc/US5CA13M.chart 5 >/tmp/hr.txt 2>/dev/null
        plot_headline_real.py /tmp/hr.txt gates/headline_real.png "US5CA13M"
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402


def parse(path):
    summary = None
    pts = []
    with open(path) as fh:
        for ln in fh:
            if ln.startswith("#") or not ln.strip():
                continue
            v = [float(x) for x in ln.split()]
            if summary is None and len(v) == 6:
                summary = v  # n rmse_naive rmse_geo mae_naive mae_geo reduction
            elif len(v) == 3:
                pts.append(v)  # truth naive geomorph
    return summary, np.array(pts)


def band_rmse(pts):
    """Per-band RMSE (shallow<10, 10<=mid<30, deep>=30) for naive and geomorph."""
    edges = [(-1e9, 10.0), (10.0, 30.0), (30.0, 1e9)]
    names = ["shallow\n(<10m)", "mid\n(10-30m)", "deep\n(>=30m)"]
    rn, rg, ns = [], [], []
    for lo, hi in edges:
        m = (pts[:, 0] >= lo) & (pts[:, 0] < hi)
        sub = pts[m]
        ns.append(len(sub))
        if len(sub):
            rn.append(float(np.sqrt(np.mean((sub[:, 1] - sub[:, 0]) ** 2))))
            rg.append(float(np.sqrt(np.mean((sub[:, 2] - sub[:, 0]) ** 2))))
        else:
            rn.append(0.0)
            rg.append(0.0)
    return names, ns, rn, rg


def scatter_panel(ax, pts):
    lim = max(pts[:, :3].max(), 1.0) * 1.05
    ax.plot([0, lim], [0, lim], "k--", lw=1, label="perfect (y=x)")
    ax.scatter(pts[:, 0], pts[:, 1], s=14, alpha=0.5, color="#2c7fb8", label="naive P1")
    ax.scatter(pts[:, 0], pts[:, 2], s=14, alpha=0.5, color="#d95f0e", label="geomorph (Stage 4)")
    ax.set_xlim(0, lim)
    ax.set_ylim(0, lim)
    ax.set_xlabel("held-out sounding depth (truth), m")
    ax.set_ylabel("predicted depth, m")
    ax.set_title("Predicted vs held-out truth (closer to y=x is better)")
    ax.legend(loc="upper left")


def bar_panel(ax, pts, reduction):
    names, ns, rn, rg = band_rmse(pts)
    x = np.arange(len(names))
    ax.bar(x - 0.2, rn, 0.4, label="naive P1", color="#2c7fb8")
    ax.bar(x + 0.2, rg, 0.4, label="geomorph (Stage 4)", color="#d95f0e")
    for i in range(len(names)):
        red = (rn[i] - rg[i]) / rn[i] * 100.0 if rn[i] > 0 else 0.0
        col = "green" if red > 0 else "red"
        ax.annotate(f"{red:+.0f}%", (i, max(rn[i], rg[i])), ha="center", va="bottom", fontsize=11, color=col)
    ax.set_xticks(x)
    ax.set_xticklabels([f"{n}\n(n={c})" for n, c in zip(names, ns)])
    ax.set_ylabel("RMSE vs held-out truth, m")
    ax.set_title(f"Per-depth-band RMSE (global reduction {reduction:+.1f}%)")
    ax.legend()


def main():
    src, out = sys.argv[1], sys.argv[2]
    chart = sys.argv[3] if len(sys.argv) > 3 else "real chart"
    summary, pts = parse(src)
    if pts.size == 0:
        raise SystemExit("no held-out points located inside the reduced hull")
    n, rmse_n, rmse_g, _, _, reduction = summary

    fig, (axs, axb) = plt.subplots(1, 2, figsize=(15, 6.5))
    scatter_panel(axs, pts)
    bar_panel(axb, pts, reduction)

    verdict = "geomorph EARNS its keep" if reduction > 0 else "geomorph does NOT beat naive (honest frontier)"
    fig.suptitle(
        f"Stage 4 HEADLINE on REAL chart {chart} — {verdict}\n"
        f"held-out cross-validation on {int(n)} soundings (NOT independent DTM): "
        f"RMSE naive {rmse_n:.2f} m vs geomorph {rmse_g:.2f} m, reduction {reduction:+.1f}%  "
        f"— advisory, NOT navigational depth",
        fontsize=12,
    )
    fig.savefig(out, dpi=120, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
