"""Shape of channel sections in a survey and the place of the greatest depth against the bend of the channel (#265).

The survey alone is measured; no surface of the product takes part. The rules are in backlog/claude/265/LEDGER.md.

usage: channel_sections.py OUTDIR NAME LEVELS SURVEY.bag [SURVEY.bag ...]     LEVELS: chart levels, "3.6,5.4,9.1"
       channel_sections.py --self-check
"""
import os
import re
import sys

import h5py
import numpy as np
from scipy.ndimage import distance_transform_edt, gaussian_filter1d, label
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.special import beta as beta_function
from skimage.morphology import remove_small_holes, skeletonize

GRID = float(os.environ.get("GRID", 2))  # m, cells of the working grid: the mean of the nodes of the survey
RELIEF = 1.0      # m, a section shallower than this below its walls says nothing about shape
MISSING = 0.05    # share of a section the survey may miss
BEND = 10.0       # R/W below which the place is a bend
X = (np.arange(50) + 0.5) / 50
rng = np.random.default_rng(263)
# Merwade & Maidment 2004, table 1: place of the thalweg, alpha1, beta1, alpha2 = beta2, k
BETA = np.array([[.1, 1.5, 8, 2.5, .2], [.2, 2.25, 7.5, 2.25, .225], [.3, 3, 6, 2, .24], [.4, 3.75, 5, 1.75, .25],
                 [.5, 3.75, 3.75, 1.5, .275]])


def read(path):
    with h5py.File(path, "r") as f:
        root = f["BAG_root"]
        meta = b"".join(root["metadata"][:].tolist()).decode("utf8", "replace")
        datum = re.search(r'VERT_(?:CS|DATUM)\[(?:"|&quot;)([^"&]*)', meta)
        step = float(re.search(r'<gco:Measure uom="m">([\d.]+)', meta)[1])
        x0, y0 = map(float, re.search(r"<gml:coordinates[^>]*>([^<]*)", meta)[1].replace(",", " ").split()[:2])
        if "varres_metadata" in root:
            return read_variable(path, root, datum, step, np.array([x0, y0]))
        k = max(1, round(GRID / step))
        rows, cols = (n // k * k for n in root["elevation"].shape)
        out = np.full((rows // k, cols // k), np.nan, np.float32)
        band = 256 * k
        for r in range(0, rows, band):  # by bands: the whole grid may not fit in memory
            z = root["elevation"][r:min(r + band, rows), :cols]
            z = np.where(z < 1e5, -z, 0), z < 1e5
            total, n = (a.reshape(a.shape[0] // k, k, cols // k, k).sum((1, 3)) for a in z)
            out[r // k:r // k + total.shape[0]] = np.where(n > 0, total / np.maximum(n, 1), np.nan)
    print(f"{os.path.basename(path)}: datum {datum and datum[1]}, step {step:g} m, {np.isfinite(out).sum()} cells of "
          f"{k * step:g} m, depth {np.nanmin(out):.1f}..{np.nanmax(out):.1f} m")
    return out, k * step, np.array([x0, y0])


def read_variable(path, root, datum, step, origin):
    """A BAG of variable resolution: the fine grids of its cells averaged on the working grid."""
    info = root["varres_metadata"][:]
    fine = root["varres_refinements"]
    fine = fine.reshape(-1) if fine.ndim == 1 else fine[0]
    shape = tuple(int(n * step / GRID) + 1 for n in info.shape)
    total, count = np.zeros(shape), np.zeros(shape, np.int32)
    for r, c in np.argwhere(info["dimensions_x"] > 0):
        m = info[r, c]
        ny, nx = int(m["dimensions_y"]), int(m["dimensions_x"])
        z = fine["depth"][int(m["index"]):int(m["index"]) + nx * ny].reshape(ny, nx)
        i = ((r * step + m["sw_corner_y"] + np.arange(ny) * m["resolution_y"]) / GRID).astype(int)
        j = ((c * step + m["sw_corner_x"] + np.arange(nx) * m["resolution_x"]) / GRID).astype(int)
        ok = (z < 1e5) & (i[:, None] < shape[0]) & (j[None] < shape[1])
        a, b = np.nonzero(ok)
        np.add.at(total, (i[a], j[b]), -z[ok])
        np.add.at(count, (i[a], j[b]), 1)
    out = np.where(count > 0, total / np.maximum(count, 1), np.nan).astype(np.float32)
    print(f"{os.path.basename(path)}: datum {datum and datum[1]}, variable step, {np.isfinite(out).sum()} cells of "
          f"{GRID:g} m, depth {np.nanmin(out):.1f}..{np.nanmax(out):.1f} m")
    return out, GRID, origin


def longest_path(mask):
    """Longest path of the skeleton, as (row, col)."""
    p = np.argwhere(skeletonize(mask))
    if len(p) < 30:
        return p[:0]
    at = np.full(np.array(mask.shape) + 2, -1)
    at[p[:, 0] + 1, p[:, 1] + 1] = np.arange(len(p))
    a, b, w = [], [], []
    for dr, dc in ((0, 1), (1, 0), (1, 1), (1, -1)):
        j = at[p[:, 0] + 1 + dr, p[:, 1] + 1 + dc]
        a.append(np.nonzero(j >= 0)[0])
        b.append(j[j >= 0])
        w.append(np.full(len(b[-1]), np.hypot(dr, dc)))
    g = coo_matrix((np.concatenate(w), (np.concatenate(a), np.concatenate(b))), shape=(len(p),) * 2).tocsr()
    start = 0
    for _ in range(2):
        d, before = dijkstra(g, directed=False, indices=start, return_predecessors=True)
        d[~np.isfinite(d)] = -1
        start, end = int(d.argmax()), start
    path = [start]
    while path[-1] != end:
        path.append(before[path[-1]])
    return p[path]


def axes(depth, cell, level):
    """Axes of the largest channels deeper than the level: (number, width, points every tenth of the width, directions)."""
    deep = remove_small_holes(np.nan_to_num(depth, nan=-1) > level, max_size=max(4, int(2000 / cell**2)))
    parts, count = label(deep, np.ones((3, 3)))
    size = np.bincount(parts.ravel())
    out = []
    for i in (np.argsort(-size[1:])[:12] + 1 if count else []):
        if size[i] * cell**2 < 2e4:
            break
        r, c = (np.nonzero((parts == i).any(k))[0] for k in (1, 0))
        lo = np.array([r[0], c[0]])
        mask = np.pad(parts[lo[0]:r[-1] + 1, lo[1]:c[-1] + 1] == i, 2)
        path = longest_path(mask)
        if not len(path):
            continue
        width = 2 * np.median(distance_transform_edt(mask)[path[:, 0], path[:, 1]]) * cell
        q = (path + lo - 2)[:, ::-1] * cell
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
        if s[-1] < 5 * width:
            continue
        t = np.arange(0, s[-1], width / 10)
        q = np.column_stack([gaussian_filter1d(np.interp(t, s, q[:, k]), 10, mode="nearest") for k in (0, 1)])
        along = np.gradient(q, axis=0)
        out.append((int(i), width, q, along / np.hypot(*along.T)[:, None]))
    return out


def sections(depth, cell, level, lines, edges=False):
    """One row per section: place, width, greatest depth, bends, and the profile h on X, left to right."""
    out = []
    for i, width, q, along in lines:
        for j in range(10, len(q) - 10, 5):
            got = one(depth, cell, level, q[j], along[j], width, edges)
            if got:
                bend = [turn(q, j, n, width / 10) for n in (55, 25)]
                out.append(dict(got, part=i, s=j * width / 10, axis_width=width, r11=bend[0], r5=bend[1]))
    return out


def turn(q, j, n, step):
    """Signed radius of the circle through the axis at j - n, j, j + n; positive = the axis turns to the left."""
    if j < n or j + n >= len(q):
        return np.nan
    a, b, c = q[j - n], q[j], q[j + n]
    u, v, w = b - a, c - b, c - a
    cross = u[0] * v[1] - u[1] * v[0]
    return np.hypot(*u) * np.hypot(*v) * np.hypot(*w) / (2 * cross) if abs(cross) > 1e-9 else np.inf


def one(depth, cell, level, p, along, width, edges):
    """The section through p: from wall to wall, left to right looking along the axis."""
    right = np.array([along[1], -along[0]])
    step = cell / 2
    reach = np.arange(0, 2 * width, step)
    sides, cut = [], False
    for way in (-1, 1):
        at = np.rint((p + way * reach[:, None] * right) / cell).astype(int)
        ok = ((at >= 0) & (at < depth.shape[::-1])).all(1)
        z = np.full(len(at), np.nan)
        z[ok] = depth[at[ok, 1], at[ok, 0]]
        shallow = np.nonzero(z <= level)[0]  # a wall is a depth that was measured, not the edge of the survey
        k = shallow[0] if len(shallow) else len(z)
        if edges and k > 1:  # second look: the survey ends for more than 10 m before the wall, and its edge is taken for the wall
            void = np.convolve(np.isnan(z[:k]), np.ones(int(10 / step) + 1), "valid") > 10 / step
            if void.any():
                k, cut = int(void.argmax()), True
        if k < 2 or k == len(z):
            return None
        if not np.isfinite(z[k - 2:k]).any():
            return None
        sides.append(z[:k])
    z = np.r_[sides[0][:0:-1], sides[1]]
    if np.isnan(z).mean() > MISSING:
        return None
    x = (np.arange(len(z)) + 0.5) / len(z)
    good = np.isfinite(z)
    z = np.interp(X, x[good], z[good])
    top = z.max()
    if top - level < RELIEF:
        return None
    return dict(cut=cut, x=p[0], y=p[1], width=len(good) * step, relief=top - level, h=(z - level) / (top - level))


def merwade(bend):
    """Distance of the thalweg from the outer bank, share of the width; mean of his two banks, eq. 5 and 6, 60 m river."""
    return np.clip(0.0815 * np.log(60 * bend) - 0.265, 0.1, 0.5)


def models(bend, width, relief):
    """Profiles h on X with the outer bank at x = 1."""
    a = merwade(bend)[:, None]
    near = 1 - X[None]  # distance from the outer bank
    b = -np.log(2) / np.log(a)
    row = np.array([[np.interp(v, BETA[:, 0], BETA[:, k]) for k in range(1, 5)] for v in a[:, 0]])[:, :, None]
    pdf = lambda x, p, q: x**(p - 1) * (1 - x)**(q - 1) / beta_function(p, q)  # noqa: E731
    beta = (pdf(near, row[:, 0], row[:, 1]) + pdf(near, row[:, 2], row[:, 2])) * row[:, 3]
    edge = np.minimum(X, 1 - X)[None]
    flat = np.ones((len(bend), 1))
    return {
        "wedge, middle (as now)": 2 * edge * flat,
        "wedge, Merwade place": np.minimum(near / a, (1 - near) / (1 - a)),
        "parabola, middle": 4 * X * (1 - X) * flat,
        "Deutsch-Wang, Merwade place": 4 * near**b * (1 - near**b),
        "beta section, Merwade": np.minimum(beta, 1),
        "trapezoid 1:3": np.minimum(1, edge * (width / relief)[:, None] / 3),
    }


def interval(value, piece):
    ids, inv = np.unique(piece, return_inverse=True)
    s, n = np.bincount(inv, value), np.bincount(inv)
    pick = rng.integers(0, len(ids), (4000, len(ids)))
    return np.quantile(s[pick].sum(1) / n[pick].sum(1), [0.025, 0.975])


def table(name, level, rows):
    get = lambda k: np.array([r[k] for r in rows])  # noqa: E731
    h, width, relief, r11, r5 = (get(k) for k in ("h", "width", "relief", "r11", "r5"))
    bend11, bend5 = np.abs(r11) / get("axis_width"), np.abs(r5) / get("axis_width")
    known = np.isfinite(r11)
    h = np.where((r11 < 0)[:, None], h[:, ::-1], h)  # axis turns left -> the outer bank is on the right, x = 1
    low = h >= 0.9
    place = (low * X).sum(1) / low.sum(1)
    piece = get("part") * 100000 + (get("s") / (10 * get("axis_width"))).astype(int)
    fits = models(np.where(known, np.clip(bend11, 0.5, 1e4), 1e4), width, relief)
    print(f"\n{name}, walls at {level:g} m: {len(rows)} sections, width {np.median(width):.0f} m, relief "
          f"{np.median(relief):.1f} m, {len(np.unique(piece))} pieces")
    result = {}
    for title, m in (("bend R/W<10", known & (bend11 < BEND)), ("straighter", known & (bend11 >= BEND)),
                     ("sharp by 5 W", np.isfinite(r5) & (bend5 < 5)), ("all", np.ones(len(rows), bool))):
        if m.sum() < 10:
            print(f"  {title}: {m.sum()} sections, too few")
            continue
        full = h[m].mean(1)
        if title == "sharp by 5 W":  # the side is taken by the short circle here
            flip = np.sign(r5[m]) != np.where(r11[m] < 0, -1, 1)
            shift = np.where(flip, 1 - place[m], place[m]) - 0.5
        else:
            shift = place[m] - 0.5
        lo, hi = interval(full, piece[m])
        slo, shi = interval(shift, piece[m])
        text = "" if title == "all" else (f"; deepest place to the outer bank {shift.mean():+.3f} W ({slo:+.3f}..{shi:+.3f}), "
                                          f"on the outer half {100 * (shift > 0).mean():.0f} %")
        if title in ("bend R/W<10", "straighter"):
            text += f", Merwade says {(0.5 - merwade(bend11[m])).mean():+.3f}"
        print(f"  {title}: {m.sum()} sections, {len(np.unique(piece[m]))} pieces; fullness {full.mean():.2f} "
              f"({lo:.2f}..{hi:.2f}){text}")
        if title == "sharp by 5 W":
            continue
        base = np.abs(h - fits["wedge, middle (as now)"])[m].mean(1)
        for k, f in fits.items():
            e = np.abs(h - f)[m].mean(1)
            deep = (((f - h) * relief[:, None])[m] > 1).mean()
            lo, hi = interval(base - e, piece[m])
            print(f"      {k:<28} mean |h - model| {e.mean():.3f}, better than the wedge by {(base - e).mean():+.3f} "
                  f"({lo:+.3f}..{hi:+.3f}); deeper than the bed by > 1 m on {100 * deep:4.1f} %")
        result[title] = full.mean(), shift.mean()
    return dict(h=h, bend11=np.where(known, bend11, np.nan), place=place, width=width, relief=relief, piece=piece,
                bend5=bend5, result=result, x=get("x"), y=get("y"), level=level)


def brief(level, rows, plain):
    """The two answers once more with the edge of the survey taken for a wall where the wall itself was not surveyed."""
    got = {k: np.array([r[k] for r in rows]) for k in ("h", "r11", "axis_width", "part", "s", "cut")}
    h = np.where((got["r11"] < 0)[:, None], got["h"][:, ::-1], got["h"])
    low = h >= 0.9
    shift = (low * X).sum(1) / low.sum(1) - 0.5
    m = np.abs(got["r11"]) / got["axis_width"] < BEND
    if m.sum() < 10:
        return
    piece = got["part"] * 100000 + (got["s"] / (10 * got["axis_width"])).astype(int)
    lo, hi = interval(shift[m], piece[m])
    print(f"  walls {level:g} m, edges of the survey taken for walls: bends {m.sum()} sections (without edges {plain}), "
          f"shift {shift[m].mean():+.3f} W ({lo:+.3f}..{hi:+.3f}), fullness {h[m].mean():.2f}")


def self_check():
    """A sine river with a known section: the measure must give back its fullness, its shift and its sign."""
    y, x = np.mgrid[0:700, 0:3000] * GRID
    phase = 2 * np.pi * x / 2400
    slope = 250 * 2 * np.pi / 2400 * np.cos(phase)
    across = (y - 700 - 250 * np.sin(phase)) / np.sqrt(1 + slope**2)  # metres to the left of the axis
    left = 0.5 + across / 200                                        # 0 at the right bank, 1 at the left one
    outer_left = np.sin(phase) > 0                                    # a crest turns right, its outer bank is the left one
    near = np.where(outer_left, 1 - left, left)
    a = 0.5 - 0.2 * np.abs(np.sin(phase))
    b = -np.log(2) / np.log(a)
    inside = (near > 0) & (near < 1)
    q = np.clip(near, 1e-9, 1)**b
    deep = np.where(inside, 3 + 8 * 4 * q * (1 - q), 2.0) + np.random.default_rng(1).normal(0, 0.05, x.shape)
    deep = deep.astype(np.float32)
    rows = sections(deep, GRID, 3.0, axes(deep, GRID, 3.0))
    got = table("self-check", 3.0, rows)["result"]["bend R/W<10"]
    print(f"\nself-check: fullness {got[0]:.3f} (parabola family 0.60..0.67), shift {got[1]:+.3f} (given 0..+0.20)")
    if not (0.58 < got[0] < 0.70 and 0.08 < got[1] < 0.20):
        sys.exit("self-check FAILED")


def main():
    if sys.argv[1] == "--self-check":
        return self_check()
    out, name, levels, *paths = sys.argv[1:]
    grids = [read(p) for p in paths]
    found = {}
    lines = {}
    for level in map(float, levels.split(",")):
        rows = []
        for n, (z, cell, origin) in enumerate(grids):
            lines[level, n] = axes(z, cell, level)
            for r in sections(z, cell, level, lines[level, n]):
                rows.append(dict(r, part=r["part"] + 100 * n, x=r["x"] + origin[0], y=r["y"] + origin[1]))
        print(f"  walls at {level:g} m: {len(rows)} sections, {sum(r['axis_width'] for r in rows) / 2000:.1f} km")
        found[level] = rows
    best = max(found, key=lambda v: (len(found[v]), v))
    if len(found[best]) < 20:
        sys.exit("too few sections")
    got = table(name, best, found[best])
    for level, rows in found.items():  # the other levels: a second look, the main one is chosen by the rule
        if level != best and len(rows) >= 20:
            other = table(name + ", second look", level, rows)
            other.pop("result")
            np.savez_compressed(os.path.join(out, f"{name}_{level:g}.npz"), **other)
    got.pop("result")
    np.savez_compressed(os.path.join(out, name + ".npz"), **got)
    print()
    for level, rows in found.items():
        more = [dict(r, part=r["part"] + 100 * n) for n, (z, cell, _) in enumerate(grids)
                for r in sections(z, cell, level, lines[level, n], edges=True)]
        if more:
            brief(level, more, sum(abs(r["r11"]) / r["axis_width"] < BEND for r in rows))


if __name__ == "__main__":
    main()
