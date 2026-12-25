"""Check of the three surfaces of demo_export against a hydrographic survey (BAG). The survey is only ever read here:
nothing is fitted to it, neither depth nor position.

The rules, fixed before the first run:
  error = depth of the surface - depth of the survey, metres; positive = the surface is deeper than the river bed;
  every node of the survey that lies in charted water of all three surfaces counts once;
  channel = inside the depth areas whose shallow limit is the deepest isobath of the chart,
    and inside its dredged areas (one depth for both limits); the rest = other water;
  "changed" = the product differs from the plain triangulation by more than 0.1 m;
  "worse" = |error| of the product exceeds that of the plain triangulation by more than 0.3 m (the largest
  uncertainty the survey states for a node);
  the interval of the mean gain comes from resampling 200 m blocks, because neighbouring nodes are not independent.

usage: survey_check.py CHART EXPORT.txt SURVEY.bag OUTDIR [NAME:x0,y0,x1,y1 ...]   (sections, chart metres)
"""
import os
import re
import sys

import h5py
import matplotlib
import numpy as np
import shapely
from pyproj import CRS, Transformer
from scipy.optimize import minimize
from scipy.spatial import cKDTree

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [here, os.path.join(here, "..")]
from chartio import parse_chart  # noqa: E402
from prep import read_export  # noqa: E402
import survey_isobaths  # noqa: E402

NAMES = {"naive": "plain triangulation", "off": "product without beds", "on": "product"}
COLOR = {"naive": "#c2410c", "off": "#7c3aed", "on": "#0369a1"}
CHANGED, WORSE, BLOCK = 0.1, 0.3, 200.0
rng = np.random.default_rng(259)


class Chart:
    def __init__(self, path):
        self.c = parse_chart(path)
        self.k = np.array([self.c["scaleX"], self.c["scaleY"]])
        geo = dict(re.findall(r"(\w+)=([-\d.]+)", next(l for l in open(path) if "GEOREF" in l)))
        self.lon, self.lat = float(geo["lon0"]) * 1e-7, float(geo["lat0"]) * 1e-7
        self.m = float(geo["mx"]), float(geo["my"])

    def bind(self, crs):
        # The chart says WGS 84 and the survey NAD83(2011); NOAA charts treat the two as one. Taken as equal: up to
        # about 1 m of position on a 1:20000 chart, inside the residual shift measured below.
        geodetic = crs.geodetic_crs
        self.fwd = Transformer.from_crs(geodetic, crs, always_xy=True)
        self.inv = Transformer.from_crs(crs, geodetic, always_xy=True)

    def to_survey(self, p):
        return np.column_stack(self.fwd.transform(self.lon + p[:, 0] / self.m[0], self.lat + p[:, 1] / self.m[1]))

    def to_chart(self, p):
        lon, lat = self.inv.transform(p[:, 0], p[:, 1])
        return np.column_stack([(lon - self.lon) * self.m[0], (lat - self.lat) * self.m[1]])

    def area(self, segments):
        s = np.array(segments, float).reshape(-1, 2, 2) / self.k
        return shapely.build_area(shapely.multilinestrings(s))


class Survey:
    """The window of a BAG around the chart. Row 0 is the south row."""

    def __init__(self, path, chart, size):
        with h5py.File(path, "r") as f:
            root = f["BAG_root"]
            meta = b"".join(root["metadata"][:].tolist()).decode("utf8", "replace")
            wkt = [w.replace("&quot;", '"') for w in re.findall(r">([^<]*CS\[[^<]*)<", meta)]
            vertical = next(w for w in wkt if w.startswith("VERT"))
            if "MLLW" not in vertical:
                sys.exit(f"the survey is not on MLLW: {vertical}")
            crs = CRS.from_wkt(next(w for w in wkt if not w.startswith("VERT")))
            crs = CRS.from_epsg(crs.to_epsg() or 6347)
            chart.bind(crs)
            x0, y0, x1, y1 = map(float, re.search(r"<gml:coordinates[^>]*>([^<]*)", meta)[1].replace(",", " ").split())
            rows, cols = root["elevation"].shape
            step = float(re.search(r'<gco:Measure uom="m">([\d.]+)', meta)[1])
            # the corners are either the first and the last node or the outer edges of the cells: the size tells which
            if np.allclose([x1 - x0, y1 - y0], [(cols - 1) * step, (rows - 1) * step]):
                corners = "nodes"
            elif np.allclose([x1 - x0, y1 - y0], [cols * step, rows * step]):
                corners, x0, y0 = "edges of the cells", x0 + step / 2, y0 + step / 2
            else:
                sys.exit("the corners do not fit the grid")
            self.step = step
            box = chart.to_survey(np.array([[0, 0], [size[0], 0], [0, size[1]], size], float))
            c0, r0 = np.maximum(np.floor((box.min(0) - [x0, y0]) / self.step).astype(int), 0)
            c1, r1 = np.ceil((box.max(0) - [x0, y0]) / self.step).astype(int) + 1
            z = root["elevation"][r0:r1, c0:c1]
            u = root["uncertainty"][r0:r1, c0:c1]
        ok = z < 1e5
        self.depth = np.where(ok, -z, np.nan)
        self.origin = np.array([x0 + c0 * self.step, y0 + r0 * self.step])
        self.rc = np.argwhere(ok)
        self.xy = self.origin + self.rc[:, ::-1] * self.step
        self.z = self.depth[ok].astype(float)
        self.u = u[ok]
        print(f"survey: {crs.name}, {vertical}, step {self.step:g} m, corners are {corners}, {len(self.z)} nodes in the frame of the chart, "
              f"depth {self.z.min():.2f}..{self.z.max():.2f} m, stated uncertainty up to {self.u.max():.2f} m")

    def at(self, p):  # nearest node
        i = np.rint((p - self.origin) / self.step).astype(int)
        inside = ((i >= 0) & (i < self.depth.shape[::-1])).all(1)
        out = np.full(len(p), np.nan)
        out[inside] = self.depth[i[inside, 1], i[inside, 0]]
        return out


def sample(surface, p):
    """Depth of the surface at points of the water; NaN on land and outside."""
    v, f, _ = surface
    t = v[f[f[:, 3] == 0][:, :3]]
    d1, d2 = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]
    t, d1, d2, det = (a[det != 0] for a in (t, d1, d2, det))
    at, tri = shapely.STRtree(shapely.polygons(t[:, :, :2])).query(shapely.points(p), predicate="intersects")
    q = p[at] - t[tri, 0, :2]
    s = (q[:, 0] * d2[tri, 1] - q[:, 1] * d2[tri, 0]) / det[tri]
    r = (d1[tri, 0] * q[:, 1] - d1[tri, 1] * q[:, 0]) / det[tri]
    out = np.full(len(p), np.nan)
    out[at] = t[tri, 0, 2] + s * d1[tri, 2] + r * d2[tri, 2]
    return out


def row(name, e):
    a = np.abs(e)
    return f"  {name:<24}{np.median(a):8.2f}{np.quantile(a, 0.9):8.2f}{a.mean():8.2f}{e.mean():+8.2f}{np.median(e):+8.2f}"


def gain(a, b, block):
    """Mean of |a| - |b| and its 95 % interval over resampled blocks."""
    ids, inv = np.unique(block, axis=0, return_inverse=True)
    inv = inv.ravel()
    s, n = np.bincount(inv, np.abs(a) - np.abs(b)), np.bincount(inv)
    pick = rng.integers(0, len(ids), (4000, len(ids)))
    lo, hi = np.quantile(s[pick].sum(1) / n[pick].sum(1), [0.025, 0.975])
    return s.sum() / n.sum(), lo, hi, len(ids)


def isobath_shift(chart, survey, level):
    """Residual shift: the move of the charted isobath that lays it best on the same isobath of the survey.

    A change of level widens the isobath on both banks, so it does not pass for a shift."""
    segs = [s for lv, ss in chart.c["contours"] if abs(lv - level) < 1e-9 for s in ss]
    if not segs:
        return None
    line = shapely.segmentize(shapely.linestrings(np.array(segs, float).reshape(-1, 2, 2) / chart.k), 5.0)
    p = chart.to_survey(shapely.get_coordinates(line))
    z = survey.depth
    found = []
    for a, b, step in ((z[:, :-1], z[:, 1:], (1, 0)), (z[:-1], z[1:], (0, 1))):
        r, c = np.nonzero((a - level) * (b - level) < 0)
        t = (level - a[r, c]) / (b[r, c] - a[r, c])
        found.append(survey.origin + survey.step * (np.column_stack([c, r]) + t[:, None] * np.array(step)))
    tree = cKDTree(np.concatenate(found))
    near = p[tree.query(p)[0] < 40]
    if len(near) < 100:
        return None

    def fit(q):
        cost = lambda s: np.minimum(tree.query(q + s)[0], 40).mean()  # noqa: E731
        starts = [minimize(cost, s, method="Nelder-Mead", options={"xatol": 0.05, "fatol": 1e-4})
                  for s in ([0, 0], [15, 0], [-15, 0], [0, 15], [0, -15])]
        return min(starts, key=lambda r: r.fun)

    whole = fit(near)
    cut = np.median(near[:, 1])
    halves = [fit(near[near[:, 1] < cut]).x, fit(near[near[:, 1] >= cut]).x]
    return whole.x, tree.query(near)[0].mean(), whole.fun, halves, len(near)


def main():
    chart_path, export_path, bag, out = sys.argv[1:5]
    chart, (surf, _) = Chart(chart_path), read_export(export_path)
    v = surf["naive"][0]
    survey = Survey(bag, chart, v[:, :2].max(0))
    p = chart.to_chart(survey.xy)

    # the reader and the sampler against themselves
    snd = np.array([[s[0], s[1], s[2]] for s in chart.c["soundings"]], float) / [*chart.k, 1]
    own = np.abs(sample(surf["naive"], snd[:, :2]) - snd[:, 2])
    trip = np.abs(chart.to_chart(chart.to_survey(snd[:, :2])) - snd[:, :2]).max()
    print(f"self-check: surface minus sounding at the soundings, largest {np.nanmax(own):.4f} m; there and back "
          f"{trip:.1e} m; {np.isnan(own).sum()} of {len(own)} soundings on land")

    depth = {k: sample(s, p) for k, s in surf.items()}
    wet = np.all([np.isfinite(d) for d in depth.values()], axis=0)
    level = max(lv for lv, _ in chart.c["contours"])
    deep = shapely.union_all([chart.area(s) for lo, hi, s in chart.c["depare"] if lo >= level - 1e-9 or lo == hi])
    shapely.prepare(deep)
    channel = shapely.contains_xy(deep, p[:, 0], p[:, 1])
    f = surf["naive"][1]
    faces = shapely.polygons(v[f[f[:, 3] == 0][:, :3]][:, :, :2])
    water = shapely.area(faces).sum()
    in_deep = shapely.area(shapely.intersection(faces, deep)).sum()
    cell = survey.step ** 2
    print(f"coverage: {100 * wet.sum() * cell / water:.0f} % of the charted water, channel "
          f"{100 * (wet & channel).sum() * cell / in_deep:.0f} %, other water "
          f"{100 * (wet & ~channel).sum() * cell / (water - in_deep):.0f} %; "
          f"{(~wet).sum()} nodes of the survey ({100 * (~wet).mean():.2f} %) fall on charted land")

    for lv in sorted({lv for lv, _ in chart.c["contours"] if lv > 0}):
        r = isobath_shift(chart, survey, lv)
        if r:
            s, before, after, half, n = r
            print(f"position by the {lv:g} m isobath ({n} points): shift east {s[0]:+.1f} north {s[1]:+.1f} m, mean "
                  f"distance {before:.1f} -> {after:.1f} m; south half {half[0].round(1)}, north half {half[1].round(1)}"
                  "; reported, NOT applied")

    p, xy, z, rc = p[wet], survey.xy[wet], survey.z[wet], survey.rc[wet]
    channel = channel[wet]
    err = {k: d[wet] - z for k, d in depth.items()}
    block = np.floor(xy / BLOCK).astype(int)
    changed = np.abs(err["on"] - err["naive"]) > CHANGED
    beds = np.abs(err["on"] - err["off"]) > CHANGED
    print("\nerror = surface - survey, m; + = the surface is too deep")
    print(f"  {'':<24}{'med|e|':>8}{'p90|e|':>8}{'mean|e|':>8}{'bias':>8}{'med e':>8}")
    for title, m in (("ALL COVERED WATER", np.ones(len(z), bool)), ("CHANNEL", channel), ("OTHER WATER", ~channel),
                     ("WHERE THE PRODUCT CHANGES THE PLAIN TRIANGULATION", changed),
                     ("WHERE THE BEDS CHANGE THE PRODUCT", beds)):
        print(f"{title}: {m.sum()} nodes, survey median {np.median(z[m]):.2f} m")
        for k in NAMES:
            print(row(NAMES[k], err[k][m]))
        for a, b in (("naive", "on"), ("naive", "off"), ("off", "on")):
            g, lo, hi, n = gain(err[a][m], err[b][m], block[m])
            print(f"  gain of {b} over {a}: {g:+.3f} m, 95 % {lo:+.3f}..{hi:+.3f} ({n} blocks)")
        d = np.abs(err["on"][m]) - np.abs(err["naive"][m])
        print(f"  product worse by > {WORSE} m on {100 * (d > WORSE).mean():.1f} %, better by > {WORSE} m on "
              f"{100 * (d < -WORSE).mean():.1f} %")

    at = chart.to_survey(snd[:, :2])
    there = survey.at(at)
    hit = np.isfinite(there)
    e = snd[hit, 2] - there[hit]
    near = cKDTree(survey.xy).query_ball_point(at[hit], 15.0)
    best = np.array([np.abs(survey.z[i] - s).min() for i, s in zip(near, snd[hit, 2])])
    print(f"\nCHARTED SOUNDINGS THEMSELVES against the survey: {hit.sum()} of {len(snd)} covered")
    print(row("sounding - survey", e))
    print(f"  the charted depth is found within 15 m to 0.3 m: {100 * (best < 0.3).mean():.0f} %")

    d = np.abs(err["on"]) - np.abs(err["naive"])
    ids, inv = np.unique(block, axis=0, return_inverse=True)
    inv = inv.ravel()
    loss, n = np.bincount(inv, d), np.bincount(inv)
    print("\nDANGEROUS SIDE: share of the covered water where the surface is deeper than the survey")
    for title, m in (("channel", channel), ("other water", ~channel)):
        for k in NAMES:
            print(f"  {title:<12}{NAMES[k]:<24}" + "  ".join(
                f"by > {t} m: {100 * (err[k][m] > t).mean():4.1f} %" for t in (0.3, 0.5, 1.0)))

    print("\nDOES A SHIFT CHANGE THE ANSWER: gain of the product over the plain triangulation in the channel, m")
    some = channel & (rc % 4 == 0).all(1)
    for r in (0, 10, 20):
        line = []
        for east, north in ((r, 0), (-r, 0), (0, r), (0, -r)) if r else ((0, 0),):
            q = chart.to_chart(xy[some] + [east, north])
            e = np.array([np.abs(sample(surf[k], q) - z[some]) for k in ("naive", "on")])
            line.append(f"({east:+d}, {north:+d}) {np.nanmean(e[0] - e[1]):+.2f}")
        print("  " + "   ".join(line))

    rows, own = survey_isobaths.compare(
        chart, survey, surf, list(NAMES), lambda q: np.isfinite(sample(surf["naive"], chart.to_chart(q))))
    survey_isobaths.report(rows, own, list(NAMES), gain, BLOCK)

    print("\nblocks of 200 m where the product loses most (chart metres of the middle of the nodes)")
    for i in np.argsort(-loss)[:6]:
        m = inv == i
        x, y = p[m].mean(0)
        print(f"  ({x:.0f}, {y:.0f}): {n[i]} nodes, mean |e| plain {np.abs(err['naive'][m]).mean():.2f} -> product "
              f"{np.abs(err['on'][m]).mean():.2f}, bias of the product {err['on'][m].mean():+.2f}, survey "
              f"{z[m].mean():.1f} m")

    draw_maps(chart, survey, rc, err, os.path.join(out, "error_maps.png"), None)
    draw_maps(chart, survey, rc, err, os.path.join(out, "error_maps_bend.png"), (1000, 1000, 3300, 3000))
    sections = [(n, np.array(c.split(","), float).reshape(2, 2)) for n, c in (a.split(":") for a in sys.argv[5:])]
    if sections:
        draw_sections(chart, survey, surf, sections, os.path.join(out, "sections.png"))


def draw_maps(chart, survey, rc, err, path, box):
    if box is None:
        lo, hi = rc.min(0), rc.max(0) + 1
    else:
        x0, y0, x1, y1 = box
        c = chart.to_survey(np.array([[x0, y0], [x1, y0], [x0, y1], [x1, y1]], float))
        lo, hi = (np.rint((b - survey.origin) / survey.step).astype(int)[::-1] for b in (c.min(0), c.max(0)))
    k = max(1, int(max(hi - lo) / 900))
    kx = chart.k
    coast = [chart.to_survey(np.array(w, float) / kx) for w in chart.c["walls"] if len(w) > 1]
    size = (hi - lo)[::-1] * survey.step
    fig, ax = plt.subplots(1, 4, figsize=(20, 1.5 + 4.3 * size[1] / size[0]), sharey=True, layout="constrained")
    ax[0].set_ylabel("m north of the corner of the picture")
    panels = [(NAMES[n], err[n], 6, "RdBu_r") for n in NAMES]
    panels.append(("|error| of the product − of the plain one", np.abs(err["on"]) - np.abs(err["naive"]), 4, "PuOr_r"))
    for a, (title, e, lim, cmap) in zip(ax, panels):
        grid = np.full(survey.depth.shape, np.nan, np.float32)
        grid[rc[:, 0], rc[:, 1]] = e
        view = grid[lo[0]:hi[0], lo[1]:hi[1]]
        r, c = np.nonzero(np.isfinite(view))
        # a pixel is the mean of its nodes, so that narrow strips of the survey do not vanish
        shape = (view.shape[0] // k + 1, view.shape[1] // k + 1)
        at = (r // k) * shape[1] + c // k
        with np.errstate(invalid="ignore"):
            view = (np.bincount(at, view[r, c], shape[0] * shape[1]) / np.bincount(at, minlength=shape[0] * shape[1])
                    ).reshape(shape)
        im = a.imshow(view, origin="lower", cmap=cmap, vmin=-lim, vmax=lim,
                      extent=(0, shape[1] * k * survey.step, 0, shape[0] * k * survey.step), interpolation="nearest")
        for w in coast:
            a.plot(*(w - survey.origin - lo[::-1] * survey.step).T, color="#555", lw=0.6)
        a.set(title=title, xlim=(0, size[0]), ylim=(0, size[1]), facecolor="#f3f4f6", xlabel="m east")
        if a is ax[2]:
            fig.colorbar(im, ax=ax[:3], shrink=0.7, label="surface − survey, m (red: too deep)")
    fig.colorbar(im, ax=ax[3], shrink=0.7, label="m (orange: product worse)")
    fig.savefig(path, dpi=130)
    plt.close(fig)


def draw_sections(chart, survey, surf, sections, path):
    fig, ax = plt.subplots(len(sections), 1, figsize=(12, 3.6 * len(sections)), layout="constrained", squeeze=False)
    snd = np.array([[s[0], s[1], s[2]] for s in chart.c["soundings"]], float) / [*chart.k, 1]
    for a, (name, ends) in zip(ax[:, 0], sections):
        length = np.hypot(*(ends[1] - ends[0]))
        s = np.arange(0, length, 0.5)
        q = ends[0] + s[:, None] * (ends[1] - ends[0]) / length
        a.fill_between(s, survey.at(chart.to_survey(q)), 30, color="#d6d3d1", label="survey", lw=0)
        for k in NAMES:
            a.plot(s, sample(surf[k], q), color=COLOR[k], lw=2, ls="--" if k == "off" else "-", label=NAMES[k])
        u = (ends[1] - ends[0]) / length
        rel = snd[:, :2] - ends[0]
        along, side = rel @ u, np.abs(rel @ np.array([-u[1], u[0]]))
        m = (side < 25) & (along > 0) & (along < length)
        a.plot(along[m], snd[m, 2], "ko", ms=6, label="charted sounding within 25 m")
        a.set(title=f"{name}: chart metres {ends[0].round()} to {ends[1].round()}, vertical scale exaggerated",
              xlabel="m across the river", ylabel="depth, m", ylim=(max(8, 1 + np.nanmax(survey.at(chart.to_survey(q)))), 0))
        a.grid(alpha=0.3)
    fig.legend(*ax[-1, 0].get_legend_handles_labels(), loc="outside lower center", ncols=5, fontsize=9)
    fig.savefig(path, dpi=110)
    plt.close(fig)


if __name__ == "__main__":
    main()
