"""Candidate place: false pits, ragged isobaths, coverage and error against a survey grid, one shaded map.
usage: sites_check.py CHART EXPORT BAG OUT.png RES"""
import re, sys, os
import numpy as np
sys.path[:0] = [sys.argv[6], sys.argv[6] + "/demo"]
from chartio import parse_chart
from prep import read_export, edges_of
from scipy.spatial import cKDTree
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.tri import Triangulation, LinearTriInterpolator
from matplotlib.colors import LightSource
chart, exp, bag, png, res = sys.argv[1:6]
c = parse_chart(chart); S, beds = read_export(exp); k = np.array([c["scaleX"], c["scaleY"]])
snd = np.array(c["soundings"], float); snd[:, :2] /= k
g = {a: float(b) for a, b in re.findall(r"(\w+)=(-?[\d.]+)", open(chart).readline())}
levels = [l for l, _ in c["contours"] if l > 0]

def extrema(v, f, sign, minp):
    """Vertices that are closed pits (sign 1: deeper than all round) with persistence > minp."""
    z = v[:, 2] * sign; e = edges_of(f); n = len(v)
    a = np.concatenate([e, e[:, ::-1]]); a = a[np.argsort(a[:, 0], kind="stable")]
    at = np.searchsorted(a[:, 0], np.arange(n + 1)); par = np.full(n, -1); out = []
    def find(i):
        while par[i] != i: par[i] = par[par[i]]; i = par[i]
        return i
    for i in np.argsort(-z, kind="stable"):
        if at[i] == at[i + 1]: continue
        r = {find(j) for j in a[at[i]:at[i + 1], 1] if par[j] >= 0}
        if not r: par[i] = i; continue
        top = max(r, key=lambda q: z[q]); par[i] = top
        for q in r - {top}:
            par[q] = top
            if z[q] - z[i] > minp: out.append((q, z[q] - z[i]))
    return out

for name in ("naive", "off", "on"):
    v, f, _ = S[name]; w = f[f[:, 3] == 0][:, :3]
    t = cKDTree(snd[:, :2]); r = []
    for sign, word in ((1, "pits"), (-1, "tops")):
        x = extrema(v, w, sign, .5)
        far = []
        for q, p in x:
            d, j = t.query(v[q, :2], k=4)
            if not ((d < 5).any()) and v[q, 2] > .5: far.append((round(p, 1), *v[q].round().astype(int)))
        far.sort(reverse=True); r.append(f"{word} {len(x)} without a sounding {len(far)} {[tuple(map(float, q)) for q in far[:4]]}")
    # isobath raggedness: turning per km on lines between charted levels
    lv = sorted({(a + b) / 2 for a, b in zip([0] + levels, levels + [snd[:, 2].max()])})
    turn = length = sharp = 0
    cs = plt.tricontour(v[:, 0], v[:, 1], w, v[:, 2], levels=lv)
    for segs in cs.allsegs:
        for s in segs:
            s = s[np.r_[True, np.hypot(*np.diff(s, axis=0).T) > 1]]
            if len(s) < 4: continue
            d = np.diff(s, axis=0); L = np.hypot(*d.T); an = np.abs((np.diff(np.arctan2(d[:, 1], d[:, 0])) + np.pi) % (2 * np.pi) - np.pi)
            length += L.sum(); turn += an.sum(); sharp += (an > np.pi / 3).sum()
    plt.close("all")
    print(name, "|", " | ".join(r), f"| turn {np.degrees(turn) / length * 1000:.0f} deg/km, sharp {sharp / length * 1000:.2f} per km")

import rasterio
from rasterio.warp import transform
opts = {"MODE": "RESAMPLED_GRID", "RES_STRATEGY": "MEAN", "RESX": res, "RESY": res} if "_VR_" in bag else {}
v, f, _ = S["on"]; w = f[f[:, 3] == 0][:, :3]
X = np.arange(v[:, 0].min(), v[:, 0].max(), 8.); Y = np.arange(v[:, 1].min(), v[:, 1].max(), 8.); GX, GY = np.meshgrid(X, Y)
Z = {}
for n in ("naive", "on"):
    a, b, _ = S[n]; b = b[b[:, 3] == 0][:, :3]
    P, Q = a[b[:, 1], :2] - a[b[:, 0], :2], a[b[:, 2], :2] - a[b[:, 0], :2]; b = b[np.abs(P[:, 0] * Q[:, 1] - P[:, 1] * Q[:, 0]) > 1e-6]
    Z[n] = LinearTriInterpolator(Triangulation(a[:, 0], a[:, 1], b), a[:, 2])(GX, GY).filled(np.nan)
if bag != 'none':
    with rasterio.open(bag, **opts) as ds:
        lon, lat = GX.ravel() / g["mx"] + g["lon0"] / 1e7, GY.ravel() / g["my"] + g["lat0"] / 1e7
        x, y = transform("EPSG:4326", ds.crs, lon, lat); band = ds.read(1); nod = ds.nodata
        r, q = rasterio.transform.rowcol(ds.transform, x, y); r, q = np.array(r, int), np.array(q, int)
        ok = (r >= 0) & (q >= 0) & (r < ds.height) & (q < ds.width); s = np.full(len(r), np.nan); s[ok] = -band[r[ok], q[ok]]
        s[np.abs(s) > 9000] = np.nan
    s = s.reshape(GX.shape); wet = ~np.isnan(Z["on"])
    print(f"survey covers {100 * (~np.isnan(s) & wet).sum() / wet.sum():.0f} % of the water, depth to {np.nanmax(np.where(wet, s, np.nan)):.0f} m")
    for n in Z:
        e = (Z[n] - s)[~np.isnan(Z[n] - s)]
        print(f"  {n}: median |e| {np.median(abs(e)):.2f} m, bias {np.median(e):+.2f}, p90 {np.percentile(abs(e), 90):.1f}")
    np.savez_compressed(png[:-4] + ".npz", X=X, Y=Y, s=s.astype("f4"), **{k_: q_.astype("f4") for k_, q_ in Z.items()})
fig, ax = plt.subplots(1, 2, figsize=(22, 11))
for a, n in zip(ax, ("naive", "on")):
    z = Z[n]; m = np.isnan(z); hs = LightSource(315, 40).hillshade(np.where(m, 0, -z), vert_exag=4, dx=8, dy=8)
    rgb = plt.cm.viridis_r(np.clip(z / np.nanmax(Z["on"]), 0, 1) ** .6)[..., :3] * (.35 + .75 * hs[..., None]); rgb[m] = .85
    a.imshow(np.clip(rgb, 0, 1), origin="lower", extent=[X[0], X[-1], Y[0], Y[-1]])
    st = np.nanmax(Z["on"]) / 14; a.contour(X, Y, z, levels=np.arange(st, 400, st), colors="k", linewidths=.5); a.set_title(n)
plt.tight_layout(); plt.savefig(png, dpi=70)
