"""Facets by the shore: do they come from the surface? Angle between neighbour triangles, by distance to the shore.
usage: facets.py SCENE.npz"""
import sys
import numpy as np
from scipy.spatial import cKDTree
D = np.load(sys.argv[1])
sh = D["shore"]; sh = np.concatenate([sh[:, 0] + (sh[:, 1] - sh[:, 0]) * t for t in np.linspace(0, 1, 6)[:-1]])
tree = cKDTree(sh)
for name in ("naive", "on"):
    v, f = D["v_" + name], D["f_" + name]
    p = v[f]; n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); n *= np.sign(n[:, 2:]); area = np.linalg.norm(n, axis=1) / 2
    ok = area > 1e-3
    e = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1); t = np.tile(np.arange(len(f)), 3)
    o = np.lexsort(e.T); e, t = e[o], t[o]
    same = (e[1:] == e[:-1]).all(1); a, b, e = t[:-1][same], t[1:][same], e[:-1][same]
    g = ok[a] & ok[b]; a, b, e = a[g], b[g], e[g]
    L = np.hypot(*(v[e[:, 0], :2] - v[e[:, 1], :2]).T); d = tree.query(v[e, :2].mean(1))[0]
    for scale in (1, 7):
        m = n * [scale, scale, 1]; m /= np.linalg.norm(m, axis=1)[:, None]
        ang = np.degrees(np.arccos(np.clip((m[a] * m[b]).sum(1), -1, 1)))
        for lo, hi in ((0, 50), (50, 150), (150, 400), (400, 9999)):
            q = (d >= lo) & (d < hi)
            i = np.argsort(ang[q]); w = np.cumsum(L[q][i]) / L[q].sum()
            print(f"{name:5} x{scale} {lo:3}-{hi:4} m from shore: edges {q.sum():6}, median length {np.median(L[q]):4.0f} m, angle by length: half under {ang[q][i][np.searchsorted(w, .5)]:4.1f}, 90 % under {ang[q][i][np.searchsorted(w, .9)]:4.1f} deg")
q = v[D["dams"]] if name == "naive" else D["v_naive"][D["dams"]]
print("bank to bank: length", np.percentile(np.hypot(*(q[:, 0, :2] - q[:, 1, :2]).T), [0, 50, 100]).round(), "places", q[::9].mean(1).round().tolist())
