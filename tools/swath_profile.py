#!/usr/bin/env python3
"""Longitudinal swath diagnostic along #238 channel axes.

Reads a site's sparse chart, #238 axes (dens.channels) and the exported
naive / off / on surfaces (export.txt) and reports, per selected axis:

  * arc length and station count,
  * exact intersections of the naive wall-to-wall dam edges with the axis,
  * dam bump dz = on_depth - naive_depth (positive: naive is shallower),
  * flat plateaus on the on centerline where wall_to_wall == 0 alone would
    look falsely clean, with chart bracket / sounding context.

Also writes a map (chart contours, swath ribbon, dam edges/crossings, plateau)
and a longitudinal profile (naive / off / on, swath min..max, dam crossings,
real soundings, chart contour levels and raw DEPARE bracket along the axis).

usage: swath_profile.py SITE_DIR OUT.png [--axis main|all|A1|1]
       [--step-m 20] [--swath-half-m 40] [--soundings-m 150]
       [--plateau-tol-m 0.05] [--plateau-min-m 250]
       [--chart FILE] [--export FILE] [--axes FILE]

SITE_DIR may hold one .chart, export.txt and dens.channels.  A literal
--chart / --export / --axes overrides discovery.  Axis labels are A<index>
with the 0-based block index of dens.channels; "main" is the longest axis.

Reads exported data only; no pipeline geometry is recomputed here.
"""
import argparse
import glob
import os
import sys

import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402
from matplotlib.cm import ScalarMappable  # noqa: E402
from matplotlib.colors import Normalize  # noqa: E402
from matplotlib.lines import Line2D  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chartio import parse_chart  # noqa: E402

SURFACES = ("naive", "off", "on")


def read_axes(path):
    """Axis blocks from dens.channels: (x, y, width) rows in chart world metres."""
    axes = []
    cur = []
    widths = []
    expect = None

    def finish():
        if cur:
            if expect is not None and len(cur) != expect:
                raise ValueError(f"{path}: AXIS claims {expect} stations, found {len(cur)}")
            axes.append((np.array(cur, dtype=float), np.array(widths, dtype=float)))

    for raw in open(path):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        w = line.split()
        if w[0] == "AXIS":
            finish()
            cur, widths = [], []
            expect = int(w[1])
        elif len(w) >= 3:
            cur.append([float(w[0]), float(w[1])])
            widths.append(float(w[2]))
    finish()
    if not axes:
        raise ValueError(f"{path}: no AXIS blocks")
    for i, (pts, _) in enumerate(axes):
        if len(pts) < 2 or len(np.unique(pts, axis=0)) < 2:
            raise ValueError(f"{path}: axis A{i} has fewer than two distinct points")
    return axes


def read_export(path):
    """Parse SURFACE naive/off/on and their water faces and wall-to-wall edges."""
    surfaces = {}
    with open(path) as fh:
        for raw in fh:
            w = raw.split()
            if not w:
                continue
            head = w[0]
            if head == "SURFACE":
                if len(w) != 5:
                    raise ValueError(f"{path}: malformed SURFACE header {raw.strip()}")
                name, nv, nf, ne = w[1], int(w[2]), int(w[3]), int(w[4])
                v = np.empty((nv, 3), dtype=float)
                for i in range(nv):
                    q = fh.readline().split()
                    if len(q) != 3:
                        raise ValueError(f"{path}: malformed vertex in {name} at {i}")
                    v[i] = (float(q[0]), float(q[1]), float(q[2]))
                f = np.empty((nf, 4), dtype=np.int64)
                for i in range(nf):
                    q = fh.readline().split()
                    if len(q) != 4:
                        raise ValueError(f"{path}: malformed face in {name} at {i}")
                    f[i] = tuple(int(t) for t in q)
                e = np.empty((ne, 4), dtype=float)
                for i in range(ne):
                    q = fh.readline().split()
                    if len(q) != 4:
                        raise ValueError(f"{path}: malformed wall edge in {name} at {i}")
                    e[i] = tuple(float(t) for t in q)
                if not np.isfinite(v).all():
                    raise ValueError(f"{path}: non-finite vertex in {name}")
                if name in SURFACES:
                    water = f[:, 3] == 0
                    surfaces[name] = {
                        "v": v,
                        "tris": f[water, :3],
                        "edges": e,
                    }
            elif head == "BED":
                for _ in range(int(w[1])):
                    fh.readline()
            else:
                if len(w) >= 2 and w[1].isdigit():
                    for _ in range(int(w[1])):
                        fh.readline()
                else:
                    raise ValueError(f"{path}: unknown export record {raw.strip()}")
    missing = [name for name in SURFACES if name not in surfaces]
    if missing:
        raise ValueError(f"{path}: missing SURFACE blocks: {', '.join(missing)}")
    return surfaces


class TinSampler:
    """Exact P1 sampling on a triangle mesh, with a deterministic bbox grid."""

    def __init__(self, verts, tris):
        if len(tris) == 0:
            raise ValueError("surface has no water triangles")
        v = verts
        t = tris
        ax, ay, za = v[t[:, 0], 0], v[t[:, 0], 1], v[t[:, 0], 2]
        bx, by, zb = v[t[:, 1], 0], v[t[:, 1], 1], v[t[:, 1], 2]
        cx, cy, zc = v[t[:, 2], 0], v[t[:, 2], 1], v[t[:, 2], 2]
        den = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
        keep = np.abs(den) > 1e-12
        if not keep.any():
            raise ValueError("surface has no non-degenerate water triangles")
        self.ax, self.ay, self.za = ax[keep], ay[keep], za[keep]
        self.bx, self.by, self.zb = bx[keep], by[keep], zb[keep]
        self.cx, self.cy, self.zc = cx[keep], cy[keep], zc[keep]
        self.den = den[keep]
        self.ids = np.arange(len(self.den))
        xmin, xmax = v[:, 0].min(), v[:, 0].max()
        ymin, ymax = v[:, 1].min(), v[:, 1].max()
        self.x0, self.y0 = float(xmin), float(ymin)
        diag = float(np.hypot(xmax - xmin, ymax - ymin))
        self.cell = max(1.0, diag / 128.0)
        bx0 = np.minimum(np.minimum(self.ax, self.bx), self.cx)
        bx1 = np.maximum(np.maximum(self.ax, self.bx), self.cx)
        by0 = np.minimum(np.minimum(self.ay, self.by), self.cy)
        by1 = np.maximum(np.maximum(self.ay, self.by), self.cy)
        grid = {}
        for i in range(len(self.den)):
            ix0 = int(np.floor((bx0[i] - self.x0) / self.cell))
            ix1 = int(np.floor((bx1[i] - self.x0) / self.cell))
            iy0 = int(np.floor((by0[i] - self.y0) / self.cell))
            iy1 = int(np.floor((by1[i] - self.y0) / self.cell))
            for ix in range(ix0, ix1 + 1):
                for iy in range(iy0, iy1 + 1):
                    grid.setdefault((ix, iy), []).append(i)
        self.grid = grid

    def sample(self, qx, qy):
        qx = np.asarray(qx, dtype=float)
        qy = np.asarray(qy, dtype=float)
        flatx = qx.ravel()
        flaty = qy.ravel()
        out = np.full(len(flatx), np.nan, dtype=float)
        for i, (px, py) in enumerate(zip(flatx, flaty)):
            cell = (int(np.floor((px - self.x0) / self.cell)), int(np.floor((py - self.y0) / self.cell)))
            for ti in self.grid.get(cell, ()):
                # barycentric coordinates (u at b, w at c)
                d = self.den[ti]
                dx, dy = px - self.ax[ti], py - self.ay[ti]
                u = (dx * (self.cy[ti] - self.ay[ti]) - (self.cx[ti] - self.ax[ti]) * dy) / d
                w = ((self.bx[ti] - self.ax[ti]) * dy - dx * (self.by[ti] - self.ay[ti])) / d
                if u >= -1e-9 and w >= -1e-9 and u + w <= 1.0 + 1e-9:
                    out[i] = (1.0 - u - w) * self.za[ti] + u * self.zb[ti] + w * self.zc[ti]
                    break
        return out.reshape(qx.shape)


def axis_geometry(pts):
    seg = np.diff(pts, axis=0)
    seg_len = np.hypot(seg[:, 0], seg[:, 1])
    if (seg_len <= 0).any():
        raise ValueError("axis has a zero-length segment")
    cum = np.concatenate([[0.0], np.cumsum(seg_len)])
    return seg, seg_len, cum


def resample_axis(pts, step):
    _, _, cum = axis_geometry(pts)
    total = float(cum[-1])
    if total <= 0.0:
        raise ValueError("axis has zero length")
    s = np.arange(0.0, total, step)
    if len(s) == 0:
        raise ValueError("axis shorter than one station step")
    x = np.interp(s, cum, pts[:, 0])
    y = np.interp(s, cum, pts[:, 1])
    dx = np.gradient(x)
    dy = np.gradient(y)
    dn = np.hypot(dx, dy)
    dn[dn == 0] = 1.0
    nx, ny = -dy / dn, dx / dn
    return s, x, y, nx, ny, total


def point_at_s(pts, cum, s):
    s = np.clip(s, 0.0, cum[-1])
    x = np.interp(s, cum, pts[:, 0])
    y = np.interp(s, cum, pts[:, 1])
    return np.asarray(x), np.asarray(y)


def dam_crossings(edges, verts, pts, cum, sampler_naive, sampler_on):
    """Exact segment intersections of naive dam edges with the axis polyline."""
    P = pts[:-1]
    S = np.diff(pts, axis=0)
    seg_len = np.hypot(S[:, 0], S[:, 1])
    sx, sy = S[:, 0], S[:, 1]
    crossings = []
    if len(edges) == 0:
        return crossings
    for ei in range(len(edges)):
        u0, u1 = int(edges[ei, 0]), int(edges[ei, 1])
        if u0 < 0 or u1 < 0 or u0 >= len(verts) or u1 >= len(verts):
            continue
        a, b = verts[u0, :2], verts[u1, :2]
        rx, ry = b[0] - a[0], b[1] - a[1]
        if rx == 0.0 and ry == 0.0:
            continue
        apx = a[0] - P[:, 0]
        apy = a[1] - P[:, 1]
        den = sx * ry - sy * rx
        good = np.abs(den) > 1e-12
        if not good.any():
            continue
        t = np.where(good, (apx * ry - apy * rx) / np.where(good, den, 1.0), -1.0)
        u = np.where(good, (apx * sy - apy * sx) / np.where(good, den, 1.0), -1.0)
        hit = good & (t >= -1e-9) & (t <= 1.0 + 1e-9) & (u >= -1e-9) & (u <= 1.0 + 1e-9)
        if not hit.any():
            continue
        for k in np.where(hit)[0]:
            tk = float(np.clip(t[k], 0.0, 1.0))
            sk = float(cum[k] + tk * seg_len[k])
            px, py = P[k] + tk * S[k]
            if crossings and crossings[-1][0] == ei and abs(crossings[-1][1] - sk) < 1e-6:
                continue
            crossings.append((ei, sk, float(px), float(py), float(edges[ei, 2])))
    crossings.sort(key=lambda q: (q[1], q[0], q[3], q[2]))
    out = []
    for ei, s, px, py, level in crossings:
        zd_n = sampler_naive.sample(np.array([px]), np.array([py]))[0]
        zd_o = sampler_on.sample(np.array([px]), np.array([py]))[0]
        out.append({"edge": ei, "s": s, "x": px, "y": py, "level": level,
                    "naive": float(zd_n), "on": float(zd_o),
                    "bump": float(zd_o - zd_n) if np.isfinite(zd_n) and np.isfinite(zd_o) else np.nan})
    return out


def project_points(px, py, pts, cum):
    """Nearest point on the axis polyline: along, perpendicular distance, foot."""
    P = pts[:-1]
    S = np.diff(pts, axis=0)
    seg_len = np.hypot(S[:, 0], S[:, 1])
    l2 = seg_len * seg_len
    along = np.full(len(px), np.nan)
    dist = np.full(len(px), np.nan)
    fx = np.full(len(px), np.nan)
    fy = np.full(len(px), np.nan)
    for i in range(len(px)):
        ax = px[i] - P[:, 0]
        ay = py[i] - P[:, 1]
        t = np.clip((ax * S[:, 0] + ay * S[:, 1]) / np.where(l2 > 0, l2, 1.0), 0.0, 1.0)
        qx = P[:, 0] + t * S[:, 0]
        qy = P[:, 1] + t * S[:, 1]
        d = np.hypot(px[i] - qx, py[i] - qy)
        k = int(np.argmin(d))
        along[i] = cum[k] + t[k] * seg_len[k]
        dist[i] = d[k]
        fx[i], fy[i] = qx[k], qy[k]
    return along, dist, fx, fy


def depare_brackets(px, py, depares):
    """Raw chart DEPARE most-specific bracket at each station (no filtering)."""
    px = np.asarray(px, dtype=float)
    py = np.asarray(py, dtype=float)
    n = len(px)
    best_span = np.full(n, np.inf)
    best_zmin = np.full(n, np.nan)
    best_zmax = np.full(n, np.nan)
    best_idx = np.full(n, -1, dtype=int)
    for di, (zmin, zmax, arr) in enumerate(depares):
        if len(arr) == 0:
            continue
        xmin = min(arr[:, 0].min(), arr[:, 2].min())
        xmax = max(arr[:, 0].max(), arr[:, 2].max())
        ymin = min(arr[:, 1].min(), arr[:, 3].min())
        ymax = max(arr[:, 1].max(), arr[:, 3].max())
        m = (px >= xmin) & (px <= xmax) & (py >= ymin) & (py <= ymax)
        if not m.any():
            continue
        qx = px[m]
        qy = py[m]
        parity = np.zeros(len(qx), dtype=bool)
        for seg in arr:
            y1, y2 = seg[1], seg[3]
            if y1 == y2:
                continue
            cross = (y1 > qy) != (y2 > qy)
            xc = seg[0] + (qy - y1) * (seg[2] - seg[0]) / (y2 - y1)
            parity ^= cross & (xc > qx)
        idx = np.where(m)[0][parity]
        if len(idx) == 0:
            continue
        span = zmax - zmin
        better = (span < best_span[idx]) | ((span == best_span[idx]) & (
            np.isnan(best_zmin[idx]) | (zmin < best_zmin[idx])))
        idx = idx[better]
        best_span[idx] = span
        best_zmin[idx] = zmin
        best_zmax[idx] = zmax
        best_idx[idx] = di
    return best_zmin, best_zmax, best_idx


def nil_mask_to_nan(vals):
    out = np.array(vals, dtype=float, copy=True)
    out[~np.isfinite(out)] = np.nan
    return out


def detect_plateaus(s, z, tol, min_len):
    """Maximal flat runs of a sampled profile (finite, max-min <= tol, length >= min_len)."""
    runs = []
    n = len(s)
    i = 0
    while i < n:
        if not np.isfinite(z[i]):
            i += 1
            continue
        lo = hi = float(z[i])
        j = i + 1
        while j < n and np.isfinite(z[j]):
            nlo, nhi = min(lo, float(z[j])), max(hi, float(z[j]))
            if nhi - nlo > tol:
                break
            lo, hi = nlo, nhi
            j += 1
        length = float(s[j - 1] - s[i])
        if length >= min_len:
            runs.append((i, j - 1))
        i = j if j > i + 1 else i + 1
    return runs


def fmt_num(v, width=6, prec=2):
    if v is None or not np.isfinite(v):
        return "n/a".rjust(width)
    return f"{v:.{prec}f}".rjust(width)


def chart_geometry(chart):
    k = np.array([chart["scaleX"], chart["scaleY"]])
    contours = []
    for lv, segs in chart["contours"]:
        if not segs:
            continue
        a = np.asarray(segs, dtype=float)
        contours.append((float(lv), a / np.array([k[0], k[1], k[0], k[1]])))
    soundings = np.asarray([[sd[0] / k[0], sd[1] / k[1], float(sd[2])] for sd in chart["soundings"]],
                           dtype=float).reshape(-1, 3)
    depares = []
    for zmin, zmax, segs in chart["depare"]:
        if not segs:
            continue
        a = np.asarray(segs, dtype=float)
        a[:, [0, 2]] /= k[0]
        a[:, [1, 3]] /= k[1]
        depares.append((float(zmin), float(zmax), a))
    return contours, soundings, depares


def analyze_axis(axis, label, args, surfaces, samplers, chart_geo):
    pts, _ = axis
    seg, seg_len, cum = axis_geometry(pts)
    _, _, total = axis_geometry(pts)
    s, x, y, nx, ny, total = resample_axis(pts, args.step_m)
    offsets = np.linspace(-args.swath_half_m, args.swath_half_m, 9) if args.swath_half_m > 0 else np.array([0.0])
    QX = x[:, None] + offsets[None, :] * nx[:, None]
    QY = y[:, None] + offsets[None, :] * ny[:, None]
    prof = {}
    for name in SURFACES:
        zc = samplers[name].sample(x, y)
        zg = samplers[name].sample(QX.ravel(), QY.ravel()).reshape(QX.shape)
        finite = np.isfinite(zg)
        zmin = np.where(finite.any(axis=1), np.min(np.where(finite, zg, np.inf), axis=1), np.nan)
        zmax = np.where(finite.any(axis=1), np.max(np.where(finite, zg, -np.inf), axis=1), np.nan)
        med = np.array([np.median(row[np.isfinite(row)]) if np.isfinite(row).any() else np.nan for row in zg])
        prof[name] = {"ctr": zc, "min": zmin, "max": zmax, "med": med}
    if not np.isfinite(prof["on"]["ctr"]).any():
        raise ValueError(f"axis {label}: on centerline lies outside every water face")

    dz = prof["on"]["ctr"] - prof["naive"]["ctr"]
    valid_dz = np.isfinite(dz)
    max_dz = float(np.max(dz[valid_dz])) if valid_dz.any() else np.nan
    max_dz_s = float(s[int(np.argmax(np.where(valid_dz, dz, -np.inf)))]) if valid_dz.any() else np.nan

    crossings = dam_crossings(surfaces["naive"]["edges"], surfaces["naive"]["v"], pts, cum,
                              samplers["naive"], samplers["on"])
    bumps = np.array([c["bump"] for c in crossings if np.isfinite(c["bump"])], dtype=float)
    max_dam_dz = float(bumps.max()) if len(bumps) else np.nan
    mean_dam_dz = float(bumps.mean()) if len(bumps) else np.nan

    contours, soundings, depares = chart_geo
    dmin, dmax, _ = depare_brackets(x, y, depares)
    # soundings: projection onto the axis polyline
    if len(soundings):
        snd_s, snd_d, _, _ = project_points(soundings[:, 0], soundings[:, 1], pts, cum)
        near_swath = snd_d <= args.soundings_m
    else:
        snd_s = np.zeros(0)
        snd_d = np.zeros(0)
        near_swath = np.zeros(0, dtype=bool)

    runs = detect_plateaus(s, prof["on"]["ctr"], args.plateau_tol_m, args.plateau_min_m)
    plateaus = []
    for i0, i1 in runs:
        s0, s1 = float(s[i0]), float(s[i1])
        z_on = prof["on"]["ctr"][i0:i1 + 1]
        z_na = prof["naive"]["ctr"][i0:i1 + 1]
        z_of = prof["off"]["ctr"][i0:i1 + 1]
        sub_dz = dz[i0:i1 + 1]
        # soundings in the swath ribbon and nearest real sounding to this stretch
        in_swath = np.where((snd_d <= args.swath_half_m) & (snd_s >= s0) & (snd_s <= s1))[0] if len(snd_s) else np.zeros(0, int)
        if len(soundings):
            dx = x[i0:i1 + 1, None] - soundings[None, :, 0]
            dy = y[i0:i1 + 1, None] - soundings[None, :, 1]
            dd = np.hypot(dx, dy)
            flat_i = int(np.argmin(dd))
            pi, si = divmod(flat_i, len(soundings))
            nearest = (float(dd[pi, si]), float(snd_s[si]), float(soundings[si, 2]))
        else:
            nearest = (np.nan, np.nan, np.nan)
        # raw DEPARE bracket coverage over plateau stations
        cov = {}
        for j in range(i0, i1 + 1):
            if np.isfinite(dmin[j]) and np.isfinite(dmax[j]):
                key = (round(float(dmin[j]), 3), round(float(dmax[j]), 3))
                cov[key] = cov.get(key, 0) + 1
        cov_pairs = sorted(cov.items(), key=lambda kv: (-kv[1], kv[0][0], kv[0][1]))
        n_plat = i1 - i0 + 1
        na_flat = bool(np.isfinite(z_na).all() and np.nanmax(z_na) - np.nanmin(z_na) <= args.plateau_tol_m)
        of_flat = bool(np.isfinite(z_of).all() and np.nanmax(z_of) - np.nanmin(z_of) <= args.plateau_tol_m)
        plateaus.append({
            "s0": s0, "s1": s1, "i0": i0, "i1": i1, "n": n_plat,
            "depth": float(np.nanmean(z_on)), "span": float(np.nanmax(z_on) - np.nanmin(z_on)),
            "dz_mean": float(np.nanmean(sub_dz)), "dz_max": float(np.nanmax(sub_dz)),
            "naive_flat": na_flat, "off_flat": of_flat,
            "in_swath": len(in_swath), "nearest": nearest,
            "dam_count": sum(1 for c in crossings if s0 <= c["s"] <= s1),
            "depare": [(k, v, v / n_plat) for k, v in cov_pairs],
        })

    return {
        "label": label, "pts": pts, "cum": cum, "total": total,
        "s": s, "x": x, "y": y, "nx": nx, "ny": ny,
        "prof": prof, "dz": dz, "max_dz": max_dz, "max_dz_s": max_dz_s,
        "crossings": crossings, "max_dam_dz": max_dam_dz, "mean_dam_dz": mean_dam_dz,
        "dam_edges": surfaces["naive"]["edges"], "naive_verts": surfaces["naive"]["v"],
        "on_w2w": len(surfaces["on"]["edges"]),
        "plateaus": plateaus, "contours": contours, "soundings": soundings,
        "snd_s": snd_s, "snd_d": snd_d, "near_swath": near_swath,
        "dep_min": dmin, "dep_max": dmax,
    }


def axis_point_on_s(res, s):
    return point_at_s(res["pts"], res["cum"], np.asarray([s], dtype=float))


def plot_axis(res, args, out_path, site_name):
    s = res["s"]
    prof = res["prof"]
    crossings = res["crossings"]
    plateaus = res["plateaus"]
    soundings = res["soundings"]
    fig, (ax_map, ax_p) = plt.subplots(
        2, 1, figsize=(14, 11.0), facecolor="#11161c",
        gridspec_kw={"height_ratios": [1.25, 1.15], "hspace": 0.24})
    fig.subplots_adjust(left=0.07, right=0.97, top=0.92, bottom=0.06)

    # ---- map ----
    ax_map.set_facecolor("#16202a")
    levels_pos = sorted(lv for lv, _ in res["contours"] if lv > 0)
    if levels_pos:
        norm = Normalize(vmin=min(levels_pos), vmax=max(levels_pos))
        cmap = plt.get_cmap("viridis")
    else:
        norm, cmap = None, None
    xspan = res["pts"][:, 0].max() - res["pts"][:, 0].min()
    yspan = res["pts"][:, 1].max() - res["pts"][:, 1].min()
    margin = max(300.0, 0.10 * max(xspan, yspan))
    mx0, mx1 = res["pts"][:, 0].min() - margin, res["pts"][:, 0].max() + margin
    my0, my1 = res["pts"][:, 1].min() - margin, res["pts"][:, 1].max() + margin
    for lv, arr in res["contours"]:
        keep = ((arr[:, [0, 2]].max(axis=1) >= mx0) & (arr[:, [0, 2]].min(axis=1) <= mx1) &
                (arr[:, [1, 3]].max(axis=1) >= my0) & (arr[:, [1, 3]].min(axis=1) <= my1))
        if not keep.any():
            continue
        segs = np.stack([arr[keep][:, [0, 1]], arr[keep][:, [2, 3]]], axis=1)
        if lv == 0:
            ax_map.add_collection(LineCollection(segs, colors="#d4c4a0", linewidths=0.9, zorder=2))
        else:
            col = cmap(norm(lv)) if cmap is not None else "#4a7fa3"
            ax_map.add_collection(LineCollection(segs, colors=[col], linewidths=0.8, zorder=2))
    # naive wall-to-wall edges and their crossings with the axis
    for e in res["dam_edges"]:
        u0, u1 = int(e[0]), int(e[1])
        if 0 <= u0 < len(res["naive_verts"]) and 0 <= u1 < len(res["naive_verts"]):
            p0, p1 = res["naive_verts"][u0, :2], res["naive_verts"][u1, :2]
            ax_map.plot([p0[0], p1[0]], [p0[1], p1[1]], color="#ff4d36", lw=0.8, alpha=0.45, zorder=3)
    for c in crossings:
        ax_map.scatter([c["x"]], [c["y"]], marker="x", s=22, c="#ff4d36", linewidths=0.9, zorder=6)
    # swath ribbon
    hw = args.swath_half_m
    if hw > 0:
        rx = np.concatenate([res["x"] + hw * res["nx"], (res["x"] - hw * res["nx"])[::-1]])
        ry = np.concatenate([res["y"] + hw * res["ny"], (res["y"] - hw * res["ny"])[::-1]])
        ax_map.fill(rx, ry, color="#00e5ff", alpha=0.18, edgecolor="#00e5ff", lw=0.6, zorder=4)
    ax_map.plot(res["x"], res["y"], color="#00e5ff", lw=1.8, zorder=5,
                label=f"axis {res['label']} ({res['total']:.0f} m, swath ±{hw:g} m)")
    longest = max(plateaus, key=lambda q: q["s1"] - q["s0"]) if plateaus else None
    for p in plateaus:
        m = (s >= p["s0"]) & (s <= p["s1"])
        if m.any():
            ax_map.plot(res["x"][m], res["y"][m], color="#ffb347", lw=3.2, zorder=5.5,
                        label="flat plateau" if p is plateaus[0] else None)
            if p is longest:
                mid = (p["s0"] + p["s1"]) / 2.0
                px, py = axis_point_on_s(res, mid)
                ax_map.annotate(f"plateau {p['depth']:.2f} m / {p['s1'] - p['s0']:.0f} m",
                                xy=(px[0], py[0]), xytext=(6, 8), textcoords="offset points",
                                color="#ffd166", fontsize=7.5, zorder=7)
    for km in np.arange(0.0, res["total"] + 1e-6, 1000.0):
        px, py = axis_point_on_s(res, km)
        ax_map.scatter(px, py, s=24, c="#ffd166", edgecolors="#111", zorder=6)
        ax_map.annotate(f"{km / 1000:.0f}k", (px[0], py[0]), xytext=(0, 6), textcoords="offset points",
                        fontsize=7, color="#ffd166", ha="center", zorder=7)
    if len(soundings):
        ax_map.scatter(soundings[:, 0], soundings[:, 1], s=10, c="#8b949e", alpha=0.55, zorder=1)
        if res["near_swath"].any():
            ns = soundings[res["near_swath"]]
            ax_map.scatter(ns[:, 0], ns[:, 1], s=18, c="#76ff03", edgecolors="#111", lw=0.4, zorder=5,
                           label=f"soundings ≤{args.soundings_m:g} m ({len(ns)})")
    ax_map.set_xlim(mx0, mx1)
    ax_map.set_ylim(my0, my1)
    ax_map.set_aspect("equal")
    fig.suptitle(
        f"{site_name} — swath ±{hw:g} m along #238 axis {res['label']} "
        f"({res['total']:.0f} m, {len(crossings)} naive dam crossings, on wall_to_wall={res['on_w2w']}, "
        f"{len(plateaus)} flat plateau{'s' if len(plateaus) != 1 else ''})",
        color="#e6edf3", fontsize=12, fontweight="bold", y=0.975)
    ax_map.tick_params(colors="#8b949e", labelsize=7)
    for spine in ax_map.spines.values():
        spine.set_color("#30363d")
    ax_map.grid(color="#2a3542", lw=0.4, alpha=0.6)
    handles, _ = ax_map.get_legend_handles_labels()
    if levels_pos and cmap is not None:
        sm = ScalarMappable(norm=norm, cmap=cmap)
        sm.set_array([])
        cbar = fig.colorbar(sm, ax=ax_map, fraction=0.025, pad=0.01)
        cbar.set_label("chart contour level (m)", color="#8b949e", fontsize=8)
        cbar.ax.tick_params(colors="#8b949e", labelsize=7)
    ax_map.legend(handles=handles + [Line2D([0], [0], marker="x", color="w", markerfacecolor="#ff4d36",
                                            markeredgecolor="#ff4d36", markersize=7, lw=0,
                                            label=f"naive dam crossings ({len(crossings)})")],
                  loc="upper left", fontsize=8, facecolor="#1c2530", labelcolor="#e6edf3")

    # ---- longitudinal profile ----
    ax_p.set_facecolor("#16202a")
    ax_p.fill_between(s, prof["naive"]["min"], prof["naive"]["max"], color="#ff4d36", alpha=0.14,
                      label="naive swath min..max")
    ax_p.fill_between(s, prof["on"]["min"], prof["on"]["max"], color="#00e5ff", alpha=0.14,
                      label="on swath min..max")
    # DEPARE bracket context (raw chart areas, most specific at station)
    if np.isfinite(res["dep_min"]).any():
        ax_p.fill_between(s, res["dep_min"], res["dep_max"], step="mid", color="#b388ff", alpha=0.10,
                          label="raw DEPARE bracket")
        ax_p.step(s, res["dep_min"], where="mid", color="#b388ff", lw=0.7, ls=":", alpha=0.8)
        ax_p.step(s, res["dep_max"], where="mid", color="#b388ff", lw=0.7, ls=":", alpha=0.8)
    # chart contour levels near the plotted depth range
    hi_ref = float(np.nanmax(prof["on"]["max"])) if np.isfinite(prof["on"]["max"]).any() else 10.0
    lo_ref = 0.0
    for lv, _ in res["contours"]:
        if lv > 0 and lv <= hi_ref + 6.0:
            ax_p.axhline(lv, color="#546e7a", lw=0.6, ls="--", alpha=0.65)
            ax_p.text(s[-1], lv, f" {lv:g} m", color="#90a4ae", fontsize=7, va="bottom", ha="right",
                      clip_on=True)
    ax_p.plot(s, prof["naive"]["ctr"], color="#ff4d36", lw=1.9, label="naive centerline")
    ax_p.plot(s, prof["off"]["ctr"], color="#ffd166", lw=1.3, ls="--", label="off centerline (no beds)")
    ax_p.plot(s, prof["on"]["ctr"], color="#00e5ff", lw=1.9, label="on centerline (product)")
    for p in plateaus:
        ax_p.axvspan(p["s0"], p["s1"], color="#ffb347", alpha=0.10,
                     label="flat plateau" if p is plateaus[0] else None)
    for c in crossings:
        ax_p.axvline(c["s"], color="#ff4d36", lw=0.7, ls=":", alpha=0.55)
    if res["near_swath"].any():
        ns_s = res["snd_s"][res["near_swath"]]
        ns_z = soundings[res["near_swath"], 2]
        ax_p.scatter(ns_s, ns_z, s=24, c="#76ff03", edgecolors="#111", lw=0.5, zorder=7,
                     label=f"real soundings ≤{args.soundings_m:g} m ({len(ns_s)})")
    if np.isfinite(res["max_dz"]) and res["max_dz"] > 0:
        i = int(np.argmax(np.where(np.isfinite(res["dz"]), res["dz"], -np.inf)))
        ax_p.scatter([s[i]], [prof["naive"]["ctr"][i]], s=80, marker="v", c="#ff4d36",
                     edgecolors="white", lw=0.8, zorder=8)
        if s[i] > 0.68 * s[-1]:
            tx, ha = s[i] - 0.14 * (s[-1] - s[0]), "right"
        else:
            tx, ha = s[i] + 0.10 * (s[-1] - s[0]), "left"
        ax_p.annotate(f"max bump +{res['max_dz']:.2f} m (s={s[i]:.0f} m)",
                      xy=(s[i], prof["naive"]["ctr"][i]),
                      xytext=(tx, prof["naive"]["ctr"][i] - 0.6),
                      color="#ff9a8b", fontsize=8.2, fontweight="bold", ha=ha,
                      arrowprops=dict(arrowstyle="->", color="#ff4d36", lw=1.1))
    # y limits: profile + bands + selected soundings, then bracket values near that range
    vals = [prof["naive"]["min"], prof["naive"]["max"], prof["on"]["min"], prof["on"]["max"],
            prof["naive"]["ctr"], prof["off"]["ctr"], prof["on"]["ctr"]]
    if res["near_swath"].any():
        vals.append(soundings[res["near_swath"], 2])
    flat_vals = [v[np.isfinite(v)] for v in vals]
    lo = float(min(v.min() for v in flat_vals if len(v)))
    hi = float(max(v.max() for v in flat_vals if len(v)))
    for arr in (res["dep_min"], res["dep_max"]):
        if np.isfinite(arr).any():
            near = arr[np.isfinite(arr) & (arr >= lo - 1.0) & (arr <= hi + 1.0)]
            if len(near):
                lo = min(lo, float(near.min()))
                hi = max(hi, float(near.max()))
    pad = max(0.35, 0.04 * max(1.0, hi - lo))
    ax_p.set_ylim(hi + pad, max(0.0, lo - pad))
    ax_p.set_xlim(s[0], s[-1])
    ax_p.set_xlabel("distance along channel axis s (m)", color="#e6edf3", fontsize=9.2)
    ax_p.set_ylabel("depth (m)  [up = shallower]", color="#e6edf3", fontsize=9.2)
    ax_p.set_title("Longitudinal swath profile: naive vs off vs on; dotted red = naive dam crossings; "
                   "purple = raw DEPARE bracket", color="#e6edf3", fontsize=10.2, fontweight="bold")
    ax_p.grid(color="#2a3542", lw=0.5)
    ax_p.tick_params(colors="#8b949e", labelsize=8)
    for spine in ax_p.spines.values():
        spine.set_color("#30363d")
    ax_p.legend(loc="lower left", fontsize=7.6, ncol=2, facecolor="#1c2530",
                edgecolor="#30363d", labelcolor="#e6edf3")
    fig.savefig(out_path, dpi=args.dpi, facecolor=fig.get_facecolor())
    plt.close(fig)


def print_summary(site_name, selected, args):
    print(f"swath_profile: {site_name}  (step={args.step_m:g} m, swath=±{args.swath_half_m:g} m, "
          f"soundings≤{args.soundings_m:g} m, plateau tol={args.plateau_tol_m:g} m / {args.plateau_min_m:g} m)")
    print("dz = on_depth - naive_depth (positive => naive is shallower / dam crest)")
    print()
    header = (f"{'axis':<5} {'len_m':>8} {'stations':>8} {'dams':>5} {'on_w2w':>6} {'max_dz':>7} "
              f"{'max_dam_dz':>10} {'mean_dam_dz':>11} {'plateaus':>8}")
    print(header)
    print("-" * len(header))
    for r in selected:
        max_d = str(int(len(r["crossings"])))
        print(f"{r['label']:<5} {r['total']:8.1f} {len(r['s']):8d} {max_d:>5} {r['on_w2w']:6d} "
              f"{fmt_num(r['max_dz'], 7)} {fmt_num(r['max_dam_dz'], 10)} "
              f"{fmt_num(r['mean_dam_dz'], 11)} {len(r['plateaus']):8d}")
    if not any(r["plateaus"] for r in selected):
        print()
        print("flat plateaus: none detected")
    for r in selected:
        if not r["plateaus"]:
            continue
        print()
        print(f"flat plateaus on {r['label']} (on centerline span ≤ {args.plateau_tol_m:g} m, "
              f"length ≥ {args.plateau_min_m:g} m):")
        for p in r["plateaus"]:
            nd, ns, nz = p["nearest"]
            near = (f"nearest {nd:.0f} m at s={ns:.0f} m ({nz:.1f} m)"
                    if np.isfinite(nd) else "no soundings")
            cov = ", ".join(f"[{a:g},{b:g}] {100.0 * frac:.0f}%" for (a, b), _, frac in p["depare"][:4])
            if not cov:
                cov = "none"
            print(f"  {r['label']} s={p['s0']:.0f}..{p['s1']:.0f} m (len={p['s1'] - p['s0']:.0f} m, "
                  f"{p['n']} st): depth={p['depth']:.2f} m (span {p['span']:.2f}), "
                  f"dz mean={p['dz_mean']:+.2f} max={p['dz_max']:+.2f}, "
                  f"naive_flat={'yes' if p['naive_flat'] else 'no'}, "
                  f"off_flat={'yes' if p['off_flat'] else 'no'}, "
                  f"dams={p['dam_count']}, soundings≤{args.swath_half_m:g} m={p['in_swath']} "
                  f"({near}), raw DEPARE={cov}")


def main(argv=None):
    ap = argparse.ArgumentParser(
        description="Longitudinal swath diagnostic along #238 channel axes (exported data only).")
    ap.add_argument("site", help="site work dir with *.chart, export.txt, dens.channels")
    ap.add_argument("out", help="output PNG path (or stem for --axis all)")
    ap.add_argument("--axis", default="main", help="main, all, or 0-based axis label/index (A1 or 1)")
    ap.add_argument("--chart", default=None, help="sparse chart file (default: SITE/*.chart)")
    ap.add_argument("--export", default=None, help="export.txt (default: SITE/export.txt)")
    ap.add_argument("--axes", default=None, help="dens.channels (default: SITE/dens.channels)")
    ap.add_argument("--step-m", type=float, default=20.0, help="station spacing along axis (m)")
    ap.add_argument("--swath-half-m", type=float, default=40.0, help="half width of the swath ribbon (m)")
    ap.add_argument("--soundings-m", type=float, default=150.0, help="real sounding capture distance to axis (m)")
    ap.add_argument("--plateau-tol-m", type=float, default=0.05, help="flat plateau depth span tolerance (m)")
    ap.add_argument("--plateau-min-m", type=float, default=250.0, help="minimum flat plateau length (m)")
    ap.add_argument("--dpi", type=int, default=150, help="PNG resolution")
    args = ap.parse_args(argv)
    if args.step_m <= 0 or args.swath_half_m < 0 or args.soundings_m < 0 or args.plateau_tol_m < 0 \
            or args.plateau_min_m < 0 or args.dpi <= 0:
        ap.error("numeric options must be positive (half-widths may be zero)")

    site = os.path.abspath(args.site)
    if not os.path.isdir(site):
        ap.error(f"site directory not found: {site}")
    chart_path = args.chart
    if chart_path is None:
        found = sorted(glob.glob(os.path.join(site, "*.chart")))
        if len(found) != 1:
            ap.error(f"expected exactly one *.chart in {site}, found {len(found)}; pass --chart")
        chart_path = found[0]
    export_path = args.export or os.path.join(site, "export.txt")
    axes_path = args.axes or os.path.join(site, "dens.channels")
    for path, what in ((chart_path, "chart"), (export_path, "export"), (axes_path, "axes")):
        if not os.path.isfile(path):
            ap.error(f"{what} file not found: {path}")
    try:
        chart = parse_chart(chart_path)
        axes = read_axes(axes_path)
        surfaces = read_export(export_path)
    except (OSError, ValueError) as exc:
        ap.error(str(exc))
    lengths = [axis_geometry(pts)[2][-1] for pts, _ in axes]
    main_idx = int(np.argmax(lengths))  # ties: first axis
    labels = [f"A{i}" for i in range(len(axes))]
    if args.axis == "main":
        indices = [main_idx]
    elif args.axis == "all":
        indices = list(range(len(axes)))
    else:
        key = args.axis.strip()
        if key.startswith("A") or key.startswith("a"):
            key = key[1:]
        try:
            idx = int(key)
        except ValueError:
            ap.error(f"--axis must be main, all, or an axis index/label, got {args.axis!r}")
        if idx < 0 or idx >= len(axes):
            ap.error(f"axis index {idx} out of range 0..{len(axes) - 1}")
        indices = [idx]

    chart_geo = chart_geometry(chart)
    if not chart_geo[0] and not len(chart_geo[1]) and not chart_geo[2]:
        ap.error(f"chart has no contours, soundings or DEPARE: {chart_path}")
    samplers = {name: TinSampler(surfaces[name]["v"], surfaces[name]["tris"]) for name in SURFACES}
    try:
        selected = [analyze_axis(axes[i], labels[i], args, surfaces, samplers, chart_geo) for i in indices]
    except ValueError as exc:
        ap.error(str(exc))
    site_name = os.path.splitext(os.path.basename(chart_path))[0]
    print_summary(site_name, selected, args)
    out = os.path.abspath(args.out)
    out_dir = os.path.dirname(out)
    if out_dir and not os.path.isdir(out_dir):
        ap.error(f"output directory not found: {out_dir}")
    if len(selected) == 1:
        plot_axis(selected[0], args, out, site_name)
        print(f"\nwrote {out}")
    else:
        stem, ext = os.path.splitext(out)
        ext = ext or ".png"
        for r in selected:
            path = f"{stem}_{r['label']}{ext}"
            plot_axis(r, args, path, site_name)
            print(f"wrote {path}")


if __name__ == "__main__":
    main()
