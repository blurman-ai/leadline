"""Geometry of the demo film: demo_export output + chart -> one .npz. Plotting only, no depth is made here.

The plain triangulation and the product have different triangles. Both are kept exactly: their edges are overlaid, so
that every small face lies in one triangle of each and carries the depths of both at its corners.

usage: prep.py CHART EXPORT.txt OUT.npz START_X START_Y   (start of the wave along the river, chart metres)
"""
import os
import sys

import numpy as np
import shapely
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from chartio import parse_chart  # noqa: E402


def read_export(path):
    lines, i, surfaces, beds = open(path).read().split("\n"), 0, {}, []

    def block(n, cols, kind):
        nonlocal i
        a = np.array(" ".join(lines[i:i + n]).split(), kind).reshape(-1, cols)
        i += n
        return a

    while i < len(lines) and lines[i]:
        w = lines[i].split()
        i += 1
        if w[0] == "SURFACE":
            v, f, e = map(int, w[2:])
            surfaces[w[1]] = block(v, 3, float), block(f, 4, int), block(e, 4, float)
        else:
            beds.append(block(int(w[1]), 3, float))
    return surfaces, beds


def edges_of(faces):
    e = np.sort(np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]]), axis=1)
    return np.unique(e, axis=0)


def plane_depths(tri_xyz, pts):
    """Depth of the plane of each triangle at the three points given for it."""
    a, u, v = tri_xyz[:, 0], tri_xyz[:, 1] - tri_xyz[:, 0], tri_xyz[:, 2] - tri_xyz[:, 0]
    det = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
    d = pts - a[:, None, :2]
    s = (d[..., 0] * v[:, None, 1] - d[..., 1] * v[:, None, 0]) / det[:, None]
    t = (u[:, None, 0] * d[..., 1] - u[:, None, 1] * d[..., 0]) / det[:, None]
    return a[:, None, 2] + s * u[:, None, 2] + t * v[:, None, 2]


def main():
    chart_path, export_path, out, sx, sy = sys.argv[1:]
    chart, (surf, beds) = parse_chart(chart_path), read_export(export_path)
    kx, ky = chart["scaleX"], chart["scaleY"]
    water = {k: (surf[k][0], surf[k][1][surf[k][1][:, 3] == 0][:, :3]) for k in ("naive", "on")}

    lines = np.concatenate([v[edges_of(f)][:, :, :2] for v, f in water.values()])
    cells = shapely.get_parts(shapely.polygonize([shapely.union_all(shapely.linestrings(lines), grid_size=1e-3)]))
    parts = shapely.get_parts(shapely.constrained_delaunay_triangles(cells))
    corners = shapely.get_coordinates(parts).reshape(-1, 4, 2)[:, :3]
    mid, depth, ok = corners.mean(1), {}, np.ones(len(corners), bool)
    for name, (v, f) in water.items():
        hit = shapely.STRtree(shapely.polygons(v[f][:, :, :2])).query(shapely.points(mid), predicate="within")
        owner = np.full(len(mid), -1)
        owner[hit[0]] = hit[1]
        ok &= owner >= 0
        depth[name] = plane_depths(v[f][owner], corners)
    area = shapely.area(parts)
    wet = shapely.area(shapely.polygons(water["on"][0][water["on"][1]][:, :, :2])).sum()
    print(f"overlay: {ok.sum()} faces, {100 * area[ok].sum() / wet:.4f} % of the water")
    if abs(area[ok].sum() / wet - 1) > 1e-4:
        sys.exit("the overlay does not cover the water")

    # distance along the water from the start: the order in which things happen in the film
    v, f = water["on"]
    e = edges_of(f)
    w = np.hypot(*(v[e[:, 0], :2] - v[e[:, 1], :2]).T)
    w[v[e, 2].max(1) < 1.6] *= 3  # by the river, not across the bend through shallow creeks
    graph = coo_matrix((w, (e[:, 0], e[:, 1])), shape=(len(v), len(v)))
    used = np.unique(f)
    tree = cKDTree(v[used, :2])
    far = dijkstra(graph, directed=False, indices=used[tree.query([float(sx), float(sy)])[1]])[used]
    far[~np.isfinite(far)] = 1e6

    def along(p):
        return far[tree.query(p.reshape(-1, 2))[1]].reshape(p.shape[:-1])

    data = {"tri": corners[ok], "z0": depth["naive"][ok], "z1": depth["on"][ok]}
    data["s"] = along(data["tri"])
    for name in ("naive", "on"):
        v, f = water[name]
        seg = v[edges_of(f)]
        data["e_" + name], data["s_" + name] = seg, along(seg[:, :, :2]).mean(1)
    v, _, dams = surf["naive"]
    data["dams"] = v[dams[:, :2].astype(int)]
    data["s_dams"] = along(data["dams"][:, :, :2]).mean(1)
    v, f, _ = surf["naive"]
    data["land"] = v[f[f[:, 3] == 1][:, :3]][:, :, :2]

    on_v = surf["on"][0]
    bed_tree, segs = cKDTree(on_v[:, :2]), []
    for b in beds:
        gap, at = bed_tree.query(b[:, :2])
        p = np.column_stack([b[:, :2], on_v[at, 2]])[gap < 0.5]
        segs += [np.stack([p[:-1], p[1:]], 1)] if len(p) > 1 else []
    data["bed"] = np.concatenate(segs)
    data["s_bed"] = along(data["bed"][:, :, :2]).mean(1)

    iso = [np.array([[x0 / kx, y0 / ky, lv, x1 / kx, y1 / ky, lv] for x0, y0, x1, y1 in
                     (np.ravel(s) for s in segments)]).reshape(-1, 2, 3) for lv, segments in chart["contours"] if lv > 0]
    data["iso"] = np.concatenate(iso)
    coast = [np.stack([np.array(l[:-1]), np.array(l[1:])], 1) / [kx, ky] for l in chart["walls"] if len(l) > 1]
    data["coast"] = np.concatenate(coast)
    data["snd"] = np.array([[s[0] / kx, s[1] / ky, s[2]] for s in chart["soundings"]])
    data["counts"] = np.array([len(surf["naive"][2]), len(surf["on"][2])])
    np.savez_compressed(out, **data)
    print({k: a.shape for k, a in data.items()}, "bank to bank", data["counts"])


if __name__ == "__main__":
    main()
