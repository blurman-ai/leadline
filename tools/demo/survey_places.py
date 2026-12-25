"""Close views of the places of survey_compare.py: survey, the last surface, and the errors of the last two.

usage: survey_places.py CHART SURVEY.bag EXPORT.txt DIR NAME:x0,y0,x1,y1:sx0,sy0,sx1,sy1 ...   (window and section, chart metres)
DIR holds too_deep.npz; pictures place_NAME.png are written there
"""
import os
import sys

import numpy as np

here = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [here, os.path.join(here, "..")]
import survey_check as sc  # noqa: E402
from prep import read_export  # noqa: E402
from survey_check import plt  # noqa: E402


def main():
    chart_path, bag, export, out = sys.argv[1:5]
    chart, (surf, beds) = sc.Chart(chart_path), read_export(export)
    survey = sc.Survey(bag, chart, surf["naive"][0][:, :2].max(0))
    d = np.load(os.path.join(out, "too_deep.npz"))
    p, z = d["p"], d["z"]
    n = sum(k.startswith("d_") for k in d.files)
    before, last = d[f"d_{n - 2}"], d[f"d_{n - 1}"]
    snd = np.array([[s[0], s[1], s[2]] for s in chart.c["soundings"]], float) / [*chart.k, 1]
    there = survey.at(chart.to_survey(snd[:, :2]))
    for spec in sys.argv[5:]:
        name, win, cut = spec.split(":")
        x0, y0, x1, y1 = map(float, win.split(","))
        ends = np.array(cut.split(","), float).reshape(2, 2)
        m = (p[:, 0] > x0) & (p[:, 0] < x1) & (p[:, 1] > y0) & (p[:, 1] < y1)
        fig = plt.figure(figsize=(17, 9.5), layout="constrained")
        upper, lower = fig.subfigures(2, 1, height_ratios=(1.7, 1))
        for a, (title, v, cmap, lo, hi) in zip(upper.subplots(1, 4), (
                ("survey, m", z, "viridis_r", 2, 14), ("last surface, m", last, "viridis_r", 2, 14),
                ("error of the one before, m", before - z, "RdBu_r", -5, 5), ("error of the last, m", last - z, "RdBu_r", -5, 5))):
            im = a.scatter(*p[m].T, c=v[m], s=1.5, lw=0, cmap=cmap, vmin=lo, vmax=hi, rasterized=True)
            upper.colorbar(im, ax=a, shrink=0.6)
            for lv, ss in chart.c["contours"]:
                for s in np.array(ss, float).reshape(-1, 2, 2) / chart.k:
                    a.plot(*s.T, color="#6b7280", lw=0.7)
            for b in beds:
                a.plot(*b[:, :2].T, color="k", lw=1)
            for q, t in zip(snd, there):
                if x0 < q[0] < x1 and y0 < q[1] < y1:
                    a.plot(q[0], q[1], "k.", ms=4)
                    a.annotate(f"{q[2]:.1f}" + (f" ({t:.1f})" if np.isfinite(t) else ""), q[:2], fontsize=9)
            a.plot(*ends.T, color="#be185d", lw=1.2, ls="--")
            a.set(title=title, xlim=(x0, x1), ylim=(y0, y1), aspect="equal")
        a = lower.subplots()
        length = np.hypot(*(ends[1] - ends[0]))
        s = np.arange(0, length, 0.5)
        q = ends[0] + s[:, None] * (ends[1] - ends[0]) / length
        bottom = survey.at(chart.to_survey(q))
        a.fill_between(s, bottom, 30, color="#d6d3d1", lw=0, label="survey")
        for k in ("naive", "on"):
            a.plot(s, sc.sample(surf[k], q), color=sc.COLOR[k], label={"naive": "plain", "on": "last surface"}[k])
        a.set(ylim=(16, 0), xlabel="m along the dashed line", ylabel="depth, m")
        a.legend()
        a.grid(alpha=0.3)
        fig.savefig(os.path.join(out, f"place_{name}.png"), dpi=80)
        plt.close(fig)


if __name__ == "__main__":
    main()
