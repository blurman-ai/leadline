"""Geometry of the Lituya Bay film: export of the engine, bottom lines, USGS relief, survey -> one .npz.

No depth is made here. The relief is cut out along the shore of the chart; within BLEND metres of that shore, on land
only, its heights are drawn down to the water line, because the two data sets have different zero levels.

usage: film_prep.py CHART EXPORT.txt THALWEGS RELIEF.tif SURVEY.bag OUT.npz
"""
import os
import re
import sys

import numpy as np
import rasterio
import shapely
from rasterio.warp import transform
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import Delaunay

here = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [here, os.path.join(here, "..")]
from chartio import parse_chart  # noqa: E402
from prep import edges_of, read_export  # noqa: E402

BLEND = 150.0
LEVELS = [(15., -900, 11100, -900, 11100), (45., -8100, 21600, -9000, 20700), (120., -30000, 42000, -30000, 42000)]

chart_path, export, lines, relief, survey, out = sys.argv[1:]
chart, (surf, _) = parse_chart(chart_path), read_export(export)
geo = {a: float(b) for a, b in re.findall(r"(\w+)=(-?[\d.]+)", open(chart_path).readline())}
k = np.array([chart["scaleX"], chart["scaleY"]])
data = {}


def lonlat(x, y):
    return x / geo["mx"] + geo["lon0"] / 1e7, y / geo["my"] + geo["lat0"] / 1e7


for name, sheet in (("naive", "naive"), ("on", "drawn")):  # the bottom as the product draws it, under the edges of its mesh
    v, f, dams = surf[sheet]
    data["v_" + name], data["f_" + name] = v, f[f[:, 3] == 0][:, :3]
    p, t, _ = surf[name]
    data["edge_" + name] = p[edges_of(t[t[:, 3] == 0][:, :3])]
data["dams"] = surf["naive"][2][:, :2].astype(int)
v, f = data["v_on"], data["f_on"]
wet = shapely.union_all(shapely.polygons(v[f][:, :, :2]), grid_size=1e-3)
whole = shapely.union_all(shapely.polygons(v[surf["drawn"][1][:, :3]][:, :, :2]), grid_size=1e-3)
shapely.prepare(wet), shapely.prepare(whole)
data["whole"] = shapely.get_coordinates(whole.convex_hull)

# relief
with rasterio.open(relief) as ds:
    def heights(x, y):
        e, n = transform("EPSG:4326", ds.crs, *lonlat(x.ravel(), y.ravel()))
        c, r = ~ds.transform * np.array([e, n])
        step = max(1, int(round((x[0, 1] - x[0, 0]) / 15)))  # coarse rings are read coarse
        c0, r0 = max(0, int(c.min()) - 2), max(0, int(r.min()) - 2)
        w = rasterio.windows.Window(c0, r0, min(ds.width, int(c.max()) + 3) - c0, min(ds.height, int(r.max()) + 3) - r0)
        a = ds.read(1, window=w, out_shape=(int(w.height // step), int(w.width // step)))
        a = np.where(a < -100, 0, a)
        return map_coordinates(a, [(r - r0) * a.shape[0] / w.height - .5, (c - c0) * a.shape[1] / w.width - .5], order=1,
                               cval=0).reshape(x.shape)

    for i, (d, x0, x1, y0, y1) in enumerate(LEVELS):
        x, y = np.meshgrid(np.arange(x0, x1 + 1, d), np.arange(y0, y1 + 1, d))
        h = heights(x, y)
        gy, gx = np.gradient(h, d)
        slope, hollow = np.hypot(gx, gy), h - gaussian_filter(h, 120 / d)
        p = np.column_stack([a.ravel() for a in (x, y, h, slope, hollow)])
        if i == 0:
            pt = shapely.points(p[:, :2])
            far = shapely.distance(pt, wet)
            near = far > 7
            w = np.clip(far / BLEND, 0, 1)
            inside = shapely.contains(whole, pt)
            p[:, 2] *= w * w * (3 - 2 * w)
            p[inside, 2] = np.maximum(p[inside, 2], np.minimum(far[inside] / 30, 1) * 1.5)  # charted land stays dry
            rim = shapely.get_coordinates(shapely.segmentize(wet.boundary, 12))
            rim = np.unique(rim.round(3), axis=0)
            q = np.concatenate([p[near], np.column_stack([rim, np.zeros((len(rim), 3))])])
            t = Delaunay(q[:, :2]).simplices
            t = t[~shapely.contains(wet, shapely.points(q[t][:, :, :2].mean(1)))]
            t = t[(q[t][:, :, 2].max(1) > .01) | shapely.contains(whole, shapely.points(q[t][:, :, :2].mean(1)))]
        else:
            q, (r, c) = p, h.shape
            a = (np.arange(r - 1)[:, None] * c + np.arange(c - 1)).ravel()
            t = np.concatenate([np.stack([a, a + 1, a + c + 1], 1), np.stack([a, a + c + 1, a + c], 1)])
            m, b = q[t][:, :, :2].mean(1), LEVELS[i - 1]
            t = t[~((m[:, 0] > b[1] + d) & (m[:, 0] < b[2] - d) & (m[:, 1] > b[3] + d) & (m[:, 1] < b[4] - d))]
            t = t[q[t][:, :, 2].max(1) > .01]
        used, t = np.unique(t, return_inverse=True)
        data[f"land{i}"], data[f"land_f{i}"] = q[used].astype("f4"), t.reshape(-1, 3)
        print("relief", d, "m:", len(used), "points, up to", q[used, 2].max().round(), "m")
box = shapely.box(-30000, -30000, 42000, 42000).difference(whole)
data["ocean"] = shapely.get_coordinates(shapely.constrained_delaunay_triangles(box)).reshape(-1, 4, 2)[:, :3]
data["shore"] = np.concatenate(
    [np.stack([c[:-1], c[1:]], 1) for c in map(shapely.get_coordinates, shapely.get_parts(wet.boundary))
     if np.hypot(*np.diff(c, axis=0).T).sum() > 100])  # a rock of a few metres shows as land: a line round it would hide it

# survey, 10 m
with rasterio.open(survey, MODE="RESAMPLED_GRID", RES_STRATEGY="MEAN", RESX="10", RESY="10") as ds:
    x, y = np.meshgrid(np.arange(0, v[:, 0].max(), 10.), np.arange(0, v[:, 1].max(), 10.))
    e, n = transform("EPSG:4326", ds.crs, *lonlat(x.ravel(), y.ravel()))
    r, c = (np.array(q, int) for q in rasterio.transform.rowcol(ds.transform, e, n))
    ok = (r >= 0) & (c >= 0) & (r < ds.height) & (c < ds.width)
    z = np.full(len(r), np.nan)
    z[ok] = -ds.read(1)[r[ok], c[ok]]
z[(np.abs(z) > 9000)] = np.nan
z[~np.isnan(z)] = np.where(shapely.contains(wet, shapely.points(x.ravel(), y.ravel()))[~np.isnan(z)], z[~np.isnan(z)], np.nan)
data["survey"] = z.reshape(x.shape).astype("f4")

data["contours"] = np.array([lv for lv, _ in chart["contours"]])
data["iso"] = np.concatenate([np.array([np.ravel(s) for s in seg]).reshape(-1, 2, 2) / k for _, seg in chart["contours"]])
data["snd"] = np.array([[s[0] / k[0], s[1] / k[1], s[2]] for s in chart["soundings"]])
rows, i, main = [w.split() for w in open(lines) if not w.startswith("#")], 0, 0
while i < len(rows):
    n, rank, joins = map(int, rows[i][1:4])
    if rank == 0 and joins < 0:
        data[f"main{main}"] = np.array(rows[i + 1:i + 1 + n], float)[:, :2]
        print("main line", main, data[f"main{main}"][[0, -1]].tolist())
        main += 1
    i += 1 + n
np.savez(out, **data)
print({a: b.shape for a, b in data.items()})
