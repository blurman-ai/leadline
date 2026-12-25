"""Several surfaces, also of earlier builds of the engine, against one survey, and the places where the last one is too deep.

Same rules and same nodes as survey_check.py, whose classes it uses: error = surface - survey, + = too deep; channel = the
depth areas below the deepest isobath of the chart and its dredged areas. Nothing is fitted to the survey.
A place = nodes of the channel where the last surface is deeper than the survey by more than 1 m, joined over gaps of up
to 10 m. What the chart says there is read off, in this order, one cause for each node:
  bank  = the survey is shallower than the depth area of the chart allows: any surface that keeps the area is too deep;
  moved = the survey has the depth of the surface, to 0.5 m, within 50 m: the depth is right, its place is not;
  deep  = the survey has no such depth within 50 m.

usage: survey_compare.py CHART SURVEY.bag OUTDIR NAME=EXPORT.txt:SURFACE ...   (the last one is the one examined)
"""
import os
import sys

import numpy as np
import shapely
from scipy.ndimage import binary_dilation, label, maximum_filter
from scipy.spatial import cKDTree

here = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [here, os.path.join(here, "..")]
import survey_check as sc  # noqa: E402
import survey_isobaths as si  # noqa: E402
from prep import read_export  # noqa: E402
from survey_check import plt  # noqa: E402

LIMIT, JOIN, NEAR, SAME = 1.0, 5, 50.0, 0.5


def disc(radius):
    y, x = np.ogrid[-radius:radius + 1, -radius:radius + 1]
    return x * x + y * y <= radius * radius


def main():
    chart_path, bag, out = sys.argv[1:4]
    chart, surf, beds = sc.Chart(chart_path), {}, {}
    for a in sys.argv[4:]:
        name, _, src = a.partition("=")
        path, _, key = src.rpartition(":")
        s, b = read_export(path)
        surf[name], beds[name] = s[key], b
    names = list(surf)
    last, before = names[-1], names[-2]
    survey = sc.Survey(bag, chart, surf[names[0]][0][:, :2].max(0))
    p = chart.to_chart(survey.xy)
    depth = {k: sc.sample(s, p) for k, s in surf.items()}
    level = max(lv for lv, _ in chart.c["contours"])
    deep = shapely.union_all([chart.area(s) for lo, hi, s in chart.c["depare"] if lo >= level - 1e-9 or lo == hi])
    shapely.prepare(deep)
    keep = np.all([np.isfinite(d) for d in depth.values()], axis=0) & shapely.contains_xy(deep, p[:, 0], p[:, 1])
    p, xy, z, rc = p[keep], survey.xy[keep], survey.z[keep], survey.rc[keep]
    depth = {k: d[keep] for k, d in depth.items()}
    err = {k: d - z for k, d in depth.items()}

    rows, own = si.compare(chart, survey, surf, names, lambda q: np.isfinite(sc.sample(surf[names[0]], chart.to_chart(q))))
    print(f"\nCHANNEL, {len(z)} nodes; error = surface - survey, m; isobaths: levels the chart does not draw, whole water")
    print(f"  {'':<18}{'med|e|':>8}{'p90|e|':>8}{'bias':>8}{'deeper>1':>10}{'shallower>1':>13}{'isobath med':>13}{'none':>7}")
    block = np.floor(xy / sc.BLOCK).astype(int)
    for k, e in err.items():
        miss = np.concatenate([r[3] for r in rows if r[2] == k and r[0] not in own])
        print(f"  {k:<18}{np.median(abs(e)):8.2f}{np.quantile(abs(e), .9):8.2f}{e.mean():+8.2f}{100 * (e > LIMIT).mean():9.1f}%"
              f"{100 * (e < -LIMIT).mean():12.1f}%{np.median(miss):13.1f}{100 * (miss >= si.FAR).mean():6.0f}%")
    print(f"  gain of {last} over {before}, mean |e|: %+.3f m, 95 %% %+.3f..%+.3f (%d blocks)" % sc.gain(err[before], err[last], block))
    print("  the same by the depth of the survey:")
    for lo, hi in ((0, 3.6), (3.6, 6), (6, 9), (9, 12), (12, 16)):
        m = (z >= lo) & (z < hi)
        print(f"    {lo:>4g}..{hi:<4g} {m.sum():7d} nodes  " + "   ".join(
            f"{k}: bias {err[k][m].mean():+.2f}, deeper {100 * (err[k][m] > LIMIT).mean():.1f} %" for k in names[-2:]))

    e = err[last]
    bad = e > LIMIT
    tree_p = cKDTree(p)
    filled = np.nan_to_num(survey.depth, nan=-9.0)
    r = int(NEAR / survey.step)
    step = 2  # deepest survey node of each 2 x 2, then a disc: the radius is right to 2 m
    h, w = (n // step * step for n in filled.shape)
    coarse = filled[:h, :w].reshape(h // step, step, w // step, step).max((1, 3))
    reach = maximum_filter(coarse, footprint=disc(r // step))
    at = np.minimum(rc // step, np.array(coarse.shape) - 1)
    around = reach[at[:, 0], at[:, 1]]
    cause = np.where(z < level, 0, np.where(around >= depth[last] - SAME, 1, 2))
    words = ("bank", "moved", "deep")
    print(f"\n{last} DEEPER THAN THE SURVEY BY MORE THAN {LIMIT:g} m: {bad.sum()} nodes; {before}: {(err[before] > LIMIT).sum()}; "
          f"new {(bad & (err[before] <= LIMIT)).sum()}, gone {(~bad & (err[before] > LIMIT)).sum()}")
    for title, m in (("all", bad), ("new", bad & (err[before] <= LIMIT))):
        print(f"  {title}: " + ", ".join(f"{c} {100 * (cause[m] == i).mean():.0f} %" for i, c in enumerate(words)))
    snd = np.array([[s[0], s[1], s[2]] for s in chart.c["soundings"]], float) / [*chart.k, 1]
    lines = [b for b in beds[last] if len(b) > 1]
    bed = shapely.union_all([shapely.linestrings(b[:, :2]) for b in lines])
    off = shapely.distance(shapely.points(p[bad]), bed)
    print(f"  distance to the line of a bed: median {np.median(off):.0f} m, p90 {np.quantile(off, .9):.0f} m; "
          f"error there: median {np.median(e[bad]):.2f}, p90 {np.quantile(e[bad], .9):.2f}, largest {e.max():.2f} m")

    # the other side of the bed, at the same distance: does the river have its depth there?
    for title, m in (("all", bad), ("new", bad & (err[before] <= LIMIT))):
        q = p[m]
        foot = shapely.get_coordinates(shapely.get_point(shapely.shortest_line(shapely.points(q), bed), 1))
        gap, j = tree_p.query(2 * foot - q)
        ok = (gap < 3) & (np.hypot(*(foot - q).T) > 5)
        o = e[j[ok]]
        print(f"  {title}: across the bed, at the same distance ({100 * ok.mean():.0f} % of them surveyed there): the surface is "
              f"too shallow on {100 * (o < 0).mean():.0f} %, by > 1 m on {100 * (o < -LIMIT).mean():.0f} %, median {np.median(o):+.2f} m")
    for title, m in (("deepened", depth[last] - depth[before] > 0.1), ("raised", depth[before] - depth[last] > 0.1)):
        if m.any():
            a, b = abs(err[before][m]), abs(e[m])
            print(f"  {last} {title} the bottom by > 0.1 m on {m.sum()} nodes: closer to the survey on {100 * (b < a).mean():.0f} %, "
                  f"mean |e| {a.mean():.2f} -> {b.mean():.2f} m")

    grid = np.zeros(survey.depth.shape, bool)
    grid[rc[bad, 0], rc[bad, 1]] = True
    lab = label(binary_dilation(grid, disc(JOIN)), np.ones((3, 3)))[0]
    ids = np.where(bad, lab[rc[:, 0], rc[:, 1]], 0)
    count = np.bincount(ids)
    count[0] = 0
    order = np.argsort(-count)[:14]
    there = survey.at(chart.to_survey(snd[:, :2]))
    print(f"  {np.count_nonzero(count)} places; the {len(order)} largest hold {100 * count[order].sum() / bad.sum():.0f} %")
    print("  no      middle      nodes   new%  survey  before   last   max e | bank moved deep % | to bed | nearest soundings: depth (survey there) at distance")
    tree = cKDTree(snd[:, :2])
    marks = []
    for n, i in enumerate(order, 1):
        m = ids == i
        c = p[m][np.argmin(np.hypot(*(p[m] - p[m].mean(0)).T))]
        marks.append(chart.to_survey(c[None])[0])
        d, j = tree.query(c, 3)
        near = "  ".join(f"{snd[q, 2]:.1f} ({there[q]:.1f}) {t:.0f} m" for t, q in zip(d, j))
        share = [100 * (cause[m] == k).mean() for k in range(3)]
        print(f"  {n:2d} ({c[0]:5.0f},{c[1]:5.0f}) {m.sum():6d} {100 * (err[before][m] <= LIMIT).mean():5.0f}% {z[m].mean():7.1f}"
              f"{depth[before][m].mean():8.1f}{depth[last][m].mean():7.1f}{e[m].max():8.2f} | {share[0]:4.0f} {share[1]:4.0f} {share[2]:4.0f}   | "
              f"{np.median(shapely.distance(shapely.points(p[m]), bed)):4.0f} m | {near}")
    draw(chart, survey, rc, bad, cause, marks, lines, os.path.join(out, "too_deep.png"))
    np.savez_compressed(os.path.join(out, "too_deep.npz"), p=p, rc=rc, z=z, cause=cause, place=ids, order=order,
                        **{f"d_{i}": depth[k] for i, k in enumerate(names)})


def draw(chart, survey, rc, bad, cause, marks, beds, path):
    def local(q):
        return chart.to_survey(np.asarray(q, float)[:, :2]) - survey.origin

    colors = ("#d97706", "#2563eb", "#dc2626")
    text = ("survey shallower than the charted depth area allows", "that depth is within 50 m: moved",
            "no such depth within 50 m")
    size = np.array(survey.depth.shape[::-1]) * survey.step
    seen = np.isfinite(survey.depth)
    lo, hi = rc.min(0), rc.max(0)
    fig, ax = plt.subplots(figsize=(11, 1 + 10 * (hi - lo)[0] / (hi - lo)[1]), layout="constrained")
    k = 3
    h, w = (n // k * k for n in seen.shape)
    ax.imshow(np.where(seen[:h, :w].reshape(h // k, k, w // k, k).any((1, 3)), 0.86, np.nan), cmap="gray", vmin=0, vmax=1,
              origin="lower", extent=(0, w * survey.step, 0, h * survey.step), interpolation="nearest")
    for c in chart.c["walls"]:
        if len(c) > 1:
            ax.plot(*local(np.array(c, float) / chart.k).T, color="#6b7280", lw=0.7)
    for b in beds:
        ax.plot(*local(b).T, color="#111827", lw=0.7)
    for i in range(3):
        m = bad & (cause == i)
        ax.scatter(*(rc[m][:, ::-1] * survey.step).T, s=1.2, color=colors[i], lw=0, label=text[i], rasterized=True)
    for n, q in enumerate(marks, 1):
        ax.annotate(str(n), q - survey.origin, xytext=(9, 9), textcoords="offset points", fontsize=11, weight="bold",
                    arrowprops={"arrowstyle": "-", "lw": 0.6})
    ax.plot([], [], color="#111827", lw=0.7, label="line of a bed of the product")
    ax.set(xlim=(max(lo[1] - 60, 0), min(hi[1] + 60, size[0])), ylim=(max(lo[0] - 60, 0), min(hi[0] + 60, size[1])),
           aspect="equal", xlabel="m east", ylabel="m north", title="Surface deeper than the survey by more than 1 m (grey: surveyed)")
    ax.legend(markerscale=8, loc="best", fontsize=9)
    fig.savefig(path, dpi=130)
    plt.close(fig)


if __name__ == "__main__":
    main()
