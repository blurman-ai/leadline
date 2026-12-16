#!/usr/bin/env python3
"""#221 chart-only feature layer on the sampling grid of the #220 P1 chart surface.

Inputs are strictly chart-only: regions_bench TSV features of the chart, chart contour/wall/land
geometry and chart soundings. No truth object/path is accepted or stored here.
"""
from __future__ import annotations

import math
from pathlib import Path

import numpy as np

from compat import CLASSES, DX, load_features_tsv

FALLBACK_W_CHART = 100.0


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def sigmoid(x):
    return 1.0 / (1.0 + np.exp(-np.clip(x, -40.0, 40.0)))


def _gauss_kernel(sigma_cells):
    r = max(1, int(math.ceil(3.0 * sigma_cells)))
    x = np.arange(-r, r + 1, dtype=np.float64)
    k = np.exp(-0.5 * (x / sigma_cells) ** 2)
    return k / k.sum()


def gauss_blur(a, sigma_cells):
    if sigma_cells <= 1e-9:
        return a.astype(np.float64).copy()
    k = _gauss_kernel(sigma_cells)
    r = len(k) // 2
    ny, nx = a.shape
    p = np.pad(a, ((0, 0), (r, r)), mode="edge")
    out = np.zeros_like(a, dtype=np.float64)
    for t, w in enumerate(k):
        out += w * p[:, t : t + nx]
    p = np.pad(out, ((r, r), (0, 0)), mode="edge")
    out2 = np.zeros_like(a, dtype=np.float64)
    for t, w in enumerate(k):
        out2 += w * p[t : t + ny, :]
    return out2


def barrier_blur(a, water, sigma_cells):
    num = gauss_blur(a * water, sigma_cells)
    den = gauss_blur(water, sigma_cells)
    return num / np.where(den > 1e-9, den, 1.0)


def parse_chart(chart_path: Path):
    """Parse chart-only geometry: contours, walls, land segments, soundings (world metres)."""
    lines = chart_path.read_text().splitlines()
    scale_x = scale_y = 100.0
    ox = oy = 0.0
    contours = []
    walls = []
    land_segs = []
    soundings = []
    i = 0
    while i < len(lines):
        line = lines[i].strip()
        if not line or line.startswith("#"):
            i += 1
            continue
        tok = line.split()
        key = tok[0]
        if key == "META":
            v = [float(x) for x in tok[1:]]
            if len(v) >= 4:
                scale_x, scale_y, ox, oy = v
            elif len(v) >= 3:
                scale_x = scale_y = v[0]
                ox, oy = v[1], v[2]
        elif key == "CONTOUR":
            level = float(tok[1])
            n = int(tok[2])
            segs = []
            for k in range(n):
                p = [float(x) for x in lines[i + 1 + k].split()]
                a = (p[0] / scale_x + ox, p[1] / scale_y + oy)
                b = (p[2] / scale_x + ox, p[3] / scale_y + oy)
                segs.append((a, b))
            contours.append((level, segs))
            i += n
        elif key == "WALL":
            n = int(tok[3])
            pts = []
            for k in range(n):
                p = [float(x) for x in lines[i + 1 + k].split()]
                pts.append((p[0] / scale_x + ox, p[1] / scale_y + oy))
            walls.append((tok[1], pts))
            i += n
        elif key == "LAND":
            n = int(tok[1])
            for k in range(n):
                p = [float(x) for x in lines[i + 1 + k].split()]
                a = (p[0] / scale_x + ox, p[1] / scale_y + oy)
                b = (p[2] / scale_x + ox, p[3] / scale_y + oy)
                land_segs.append((a, b))
            i += n
        elif key == "SOUNDING":
            n = int(tok[1])
            for k in range(n):
                p = lines[i + 1 + k].split()
                if len(p) >= 2:
                    depth = float(p[2]) if len(p) >= 3 else float("nan")
                    soundings.append((float(p[0]) / scale_x + ox, float(p[1]) / scale_y + oy, depth))
            i += n
        elif key == "DEPARE":
            i += int(tok[3])
        i += 1
    return {
        "contours": contours,
        "walls": walls,
        "land_segs": land_segs,
        "soundings": soundings,
    }


def chart_scale(geom, nx, ny, dx, dy):
    """Chart-only characteristic scales.

    w_chart = A / L_contour (mean contour-strip width, metres); fallback if no contours.
    h_med = sampling cell edge length dx (grid node spacing; declared in SCENE_MAP.md).
    """
    area = (nx - 1) * dx * (ny - 1) * dy
    length = 0.0
    for _lvl, segs in geom["contours"]:
        for a, b in segs:
            length += math.hypot(b[0] - a[0], b[1] - a[1])
    w_chart = area / length if length > 1e-9 else FALLBACK_W_CHART
    return float(w_chart), float(dx)


def rasterize_land(geom, nx, ny, x0, y0, dx, dy):
    """Even-odd point-in-polygon over all chart LAND boundary segments."""
    segs = geom["land_segs"]
    if not segs:
        return np.zeros((ny, nx), dtype=bool)
    xs = x0 + np.arange(nx) * dx
    ys = y0 + np.arange(ny) * dy
    xx, yy = np.meshgrid(xs, ys)
    inside = np.zeros((ny, nx), dtype=bool)
    for a, b in segs:
        x1, y1 = a
        x2, y2 = b
        if y1 == y2:
            continue
        cond = (y1 > yy) != (y2 > yy)
        x_int = x1 + (yy - y1) * (x2 - x1) / (y2 - y1)
        inside ^= cond & (xx < x_int)
    return inside


def barrier_masks(geom, water, nx, ny, x0, y0, dx, dy):
    """Boolean masks of blocked grid edges (horizontal/vertical) for walls and land."""
    blocked_h = np.zeros((ny, nx - 1), dtype=bool)
    blocked_v = np.zeros((ny - 1, nx), dtype=bool)
    land = ~water.astype(bool)
    blocked_h |= land[:, :-1] | land[:, 1:]
    blocked_v |= land[:-1, :] | land[1:, :]
    wall_segs = []
    for _name, pts in geom["walls"]:
        for k in range(len(pts) - 1):
            wall_segs.append((pts[k], pts[k + 1]))
    if wall_segs:
        xmh, ymh = np.meshgrid(x0 + (np.arange(nx - 1) + 0.5) * dx, y0 + np.arange(ny) * dy)
        xmv, ymv = np.meshgrid(x0 + np.arange(nx) * dx, y0 + (np.arange(ny - 1) + 0.5) * dy)
        tol = 0.55 * dx
        for a, b in wall_segs:
            ax, ay = a
            bx, by = b
            vx, vy = bx - ax, by - ay
            l2 = vx * vx + vy * vy
            if l2 < 1e-12:
                continue
            t = np.clip(((xmh - ax) * vx + (ymh - ay) * vy) / l2, 0.0, 1.0)
            d = np.hypot(xmh - (ax + t * vx), ymh - (ay + t * vy))
            blocked_h |= d <= tol
            t = np.clip(((xmv - ax) * vx + (ymv - ay) * vy) / l2, 0.0, 1.0)
            d = np.hypot(xmv - (ax + t * vx), ymv - (ay + t * vy))
            blocked_v |= d <= tol
    return blocked_h, blocked_v


def bilinear_sample(a, x, y, x0, y0, dx, dy):
    ny, nx = a.shape
    fx = np.clip((x - x0) / dx, 0.0, nx - 1.000001)
    fy = np.clip((y - y0) / dy, 0.0, ny - 1.000001)
    i0 = fx.astype(int)
    j0 = fy.astype(int)
    tx = fx - i0
    ty = fy - j0
    v00 = a[j0, i0]
    v10 = a[j0, i0 + 1]
    v01 = a[j0 + 1, i0]
    v11 = a[j0 + 1, i0 + 1]
    return (v00 * (1 - tx) + v10 * tx) * (1 - ty) + (v01 * (1 - tx) + v11 * tx) * ty


def compute_flow_accum(z, water, blocked_h, blocked_v, dx, w_chart):
    """Deterministic steepest-descent flow accumulation (D8) on the grid; sinks retain area."""
    ny, nx = z.shape
    wm = water > 0.5
    best = np.zeros_like(z)
    down = np.full((ny, nx, 2), -1, dtype=np.int32)
    moves = [(0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)]
    for dj, di in moves:
        dist = dx * math.sqrt(2.0) if dj != 0 and di != 0 else dx
        j_src = np.arange(max(0, -dj), ny - max(0, dj))
        i_src = np.arange(max(0, -di), nx - max(0, di))
        jj, ii = np.meshgrid(j_src, i_src, indexing="ij")
        jd = jj + dj
        id_ = ii + di
        ok = wm[jj, ii] & wm[jd, id_]
        if dj == 0:
            ei = ii if di > 0 else ii - 1
            ok &= ~blocked_h[jj, np.clip(ei, 0, nx - 2)]
        elif di == 0:
            ej = jj if dj > 0 else jj - 1
            ok &= ~blocked_v[np.clip(ej, 0, ny - 2), ii]
        else:
            ei = ii if di > 0 else ii - 1
            ej = jj if dj > 0 else jj - 1
            ok &= ~blocked_h[jj, np.clip(ei, 0, nx - 2)]
            ok &= ~blocked_v[np.clip(ej, 0, ny - 2), ii]
        slope_dir = np.where(ok, (z[jd, id_] - z[jj, ii]) / dist, -1.0)
        cand = (slope_dir > best[jj, ii]) & (slope_dir > 0.0)
        if np.any(cand):
            cj, ci = jj[cand], ii[cand]
            best[cj, ci] = slope_dir[cand]
            down[cj, ci, 0] = jd[cand]
            down[cj, ci, 1] = id_[cand]
    idx = np.flatnonzero(wm.ravel())
    zflat = z.ravel()
    order = idx[np.lexsort((idx, zflat[idx]))]
    acc = np.where(wm.ravel(), 1.0, 0.0)
    down_flat = down.reshape(-1, 2)
    for p in order:
        dj, di = down_flat[p]
        if dj >= 0:
            acc[dj * nx + di] += acc[p]
    acc = acc.reshape(ny, nx)
    a_scale = max(1.0, w_chart / dx)
    log_acc = np.where(wm, np.log1p(acc / a_scale), 0.0)
    return acc, log_acc


def structure_tensor(gx, gy, water, sigma_cells):
    jxx = barrier_blur(gx * gx, water, sigma_cells)
    jxy = barrier_blur(gx * gy, water, sigma_cells)
    jyy = barrier_blur(gy * gy, water, sigma_cells)
    return jxx, jxy, jyy


def robust_scale(a, water, q=90.0):
    vals = np.abs(a[water > 0.5])
    if vals.size == 0:
        return 1.0
    s = float(np.percentile(vals, q))
    return s if s > 1e-9 else 1.0


def build_features(chart_path: Path, tsv_path: Path, nx: int = 121, ny: int = 101,
                   x0: float = 0.0, y0: float = 0.0, dx: float = 10.0, dy: float = 10.0):
    """Build the chart-only feature dict (no truth) for one scene/grid resolution."""
    feat = load_features_tsv(Path(tsv_path), nx, ny)
    geom = parse_chart(Path(chart_path))
    w_chart, h_med = chart_scale(geom, nx, ny, dx, dy)
    land = rasterize_land(geom, nx, ny, x0, y0, dx, dy)
    in_tin = np.isfinite(feat["z_p1"])
    water = (~land & in_tin).astype(np.float64)
    blocked_h, blocked_v = barrier_masks(geom, water, nx, ny, x0, y0, dx, dy)
    z = np.where(in_tin, feat["z_p1"], 0.0)  # Masked cells carry zero weight in the feature calculations.
    wf = water > 0.5
    zvals = z[wf]
    relief = float(np.percentile(zvals, 95) - np.percentile(zvals, 5)) if zvals.size else 1.0
    relief = max(relief, 1e-3)

    sigma_cell = lambda s_m: max(0.35, s_m / dx)
    z_sm1 = barrier_blur(z, water, 1.5)
    z_sm2 = barrier_blur(z, water, 2.5)

    # multi-scale TPI / BPI (positive = locally deeper; depth positive down)
    scales = {"05": 0.5 * w_chart, "1": 1.0 * w_chart, "2": 2.0 * w_chart,
              "loc": max(2.5 * dx, 0.2 * w_chart)}
    tpi = {}
    for key, s_m in scales.items():
        zs = barrier_blur(z, water, sigma_cell(s_m))
        tpi[key] = (z - zs) * water
    bpi = (barrier_blur(z, water, sigma_cell(scales["2"]))
           - barrier_blur(z, water, sigma_cell(scales["05"]))) * water

    # grid-curvature, positive at depth local maximum (pit/channel/bay centre)
    nb_sum = np.zeros_like(z)
    nb_cnt = np.zeros_like(z)
    nb_sum[:, 1:] += np.where(~blocked_h[:, :] & (water[:, 1:] > 0.5), z_sm1[:, :-1], 0.0)
    nb_cnt[:, 1:] += np.where(~blocked_h[:, :] & (water[:, 1:] > 0.5), 1.0, 0.0)
    nb_sum[:, :-1] += np.where(~blocked_h[:, :] & (water[:, :-1] > 0.5), z_sm1[:, 1:], 0.0)
    nb_cnt[:, :-1] += np.where(~blocked_h[:, :] & (water[:, :-1] > 0.5), 1.0, 0.0)
    nb_sum[1:, :] += np.where(~blocked_v[:, :] & (water[1:, :] > 0.5), z_sm1[:-1, :], 0.0)
    nb_cnt[1:, :] += np.where(~blocked_v[:, :] & (water[1:, :] > 0.5), 1.0, 0.0)
    nb_sum[:-1, :] += np.where(~blocked_v[:, :] & (water[:-1, :] > 0.5), z_sm1[1:, :], 0.0)
    nb_cnt[:-1, :] += np.where(~blocked_v[:, :] & (water[:-1, :] > 0.5), 1.0, 0.0)
    kap = np.where(nb_cnt > 0.0, (nb_cnt * z_sm1 - nb_sum) / (2.0 * dx * dx), 0.0) * water

    # slope from smoothed surface
    gy, gx = np.gradient(z_sm2, dy, dx)
    gx = gx * water
    gy = gy * water
    slope = np.hypot(gx, gy) * water

    # contour geometry fields filled with scene-scale fallbacks
    w_m = feat["w_m"]
    w_fill = np.where(np.isfinite(w_m), w_m, w_chart)
    steep = feat["steep"]
    steep_fill = np.where(np.isfinite(steep), steep, slope)
    parallel = np.where(np.isfinite(feat["parallel_deg"]), feat["parallel_deg"], 0.0)
    chord = np.where(np.isfinite(feat["p1_chord_dev"]), feat["p1_chord_dev"], 0.0)

    # sounding residual field with kernel tied to chart sounding spacing
    snd = geom["soundings"]
    if snd:
        arr = np.asarray([(s[0], s[1]) for s in snd], dtype=np.float64)
        dmat = np.hypot(arr[:, None, 0] - arr[None, :, 0], arr[:, None, 1] - arr[None, :, 1])
        np.fill_diagonal(dmat, 1.0e9)
        snd_spacing = float(np.median(dmat.min(axis=1)))
    else:
        snd_spacing = float(w_chart)
    snd_spacing = max(snd_spacing, dx)
    xs = x0 + np.arange(nx) * dx
    ys = y0 + np.arange(ny) * dy
    xx, yy = np.meshgrid(xs, ys)
    num = np.zeros((ny, nx))
    den = np.zeros((ny, nx))
    kernel_s = max(1.0, 0.5 * snd_spacing)
    coverage = in_tin.astype(np.float64)
    for sx, sy, sd in snd:
        if not np.isfinite(sd):
            continue
        x, y = np.array([sx]), np.array([sy])
        weight = float(bilinear_sample(coverage, x, y, x0, y0, dx, dy)[0])
        if weight <= 0.0:
            continue
        zi = float(bilinear_sample(z, x, y, x0, y0, dx, dy)[0]) / weight
        res = sd - zi
        wgt = np.exp(-0.5 * (((xx - sx) ** 2 + (yy - sy) ** 2) / (kernel_s * kernel_s)))
        num += wgt * res
        den += wgt
    snd_resid = np.where(den > 1e-6, num / np.maximum(den, 1e-6), 0.0) * water
    snd_dens = den / max(float(den.max()), 1e-9)

    # wall / coast band, scale-tied
    d_wall = feat["d_wall"]
    d_land = feat["d_land"]
    d_bar = np.minimum(np.where(np.isfinite(d_wall), d_wall, 1e9),
                       np.where(np.isfinite(d_land), d_land, 1e9))
    q_wall = np.where(d_bar < 1e8, 1.0 - ramp(d_bar, 0.1 * w_chart, 0.5 * w_chart), 0.0)

    # structure tensors at rho = {0.5, 1} * w_chart (stored as raw J components)
    tensors = {}
    for factor in (0.5, 1.0):
        rho = factor * w_chart
        tensors[str(factor)] = structure_tensor(gx, gy, water, sigma_cell(rho))

    # flow accumulation (chart-only)
    acc, log_acc = compute_flow_accum(z, water, blocked_h, blocked_v, dx, w_chart)

    feat.update({
        "z": z, "water": water, "land": land.astype(np.float64), "in_tin": in_tin,
        "blocked_h": blocked_h, "blocked_v": blocked_v,
        "w_chart": np.float64(w_chart), "h_med": np.float64(h_med),
        "dx": np.float64(dx), "dy": np.float64(dy), "nx": nx, "ny": ny,
        "relief": np.float64(relief), "snd_spacing": np.float64(snd_spacing),
        "tpi05": tpi["05"], "tpi1": tpi["1"], "tpi2": tpi["2"], "tpi_loc": tpi["loc"],
        "bpi1": bpi, "kap": kap, "slope": slope, "gx": gx, "gy": gy,
        "w_fill": w_fill, "steep_fill": steep_fill, "parallel": parallel, "chord": chord,
        "snd_resid": snd_resid, "snd_dens": snd_dens, "q_wall": q_wall,
        "flow_accum": acc, "flow_log": log_acc,
        "tensors": tensors,
    })
    feat["q"] = build_unaries(feat)
    return feat


def build_unaries(feat):
    """Chart-only soft unary scores q_r in [0,1] (common input for A/B/C/D/E baselines).

    Terms use chart-only feature fields normalised by scene-robust p90|f| over water, or
    dimensionless chart steepness; no truth statistic enters. Signs: depth positive down, so
    TPI > 0 is locally deeper (channel/pit/bay), TPI < 0 shallower (bank/shoal).
    """
    wf = feat["water"] > 0.5
    water = feat["water"]

    def nrm(f):
        return f / robust_scale(f, water, 90.0)

    tn_loc = nrm(feat["tpi_loc"])
    tn1 = nrm(feat["tpi1"])
    tn2 = nrm(feat["tpi2"])
    kn = nrm(feat["kap"])

    # compact deep depression: strong local TPI + strong depth-max curvature
    q_pit = (sigmoid((tn_loc - 0.80) / 0.30) * sigmoid((kn - 0.50) / 0.25)) * water

    # shoal/bank: local shallow anomaly, gated by chart bank evidence (bank_mu) so flat-shelf
    # facet noise with near-zero bank_mu does not create false shoals
    shallow = 0.8 * np.maximum(0.0, -tn1) + np.maximum(0.0, -tn_loc) + 1.0 * np.maximum(0.0, -kn)
    q_bank = (sigmoid((shallow - 0.45) / 0.20) * sigmoid((feat["bank_mu"] - 0.30) / 0.05)) * water

    # elongated/deep trough: deep TPI anomaly; merge-tree deep persistence is low in troughs
    # (soft factor, not a hard gate because a shallow bank splits the trough in the tree);
    # compact pit suppressed separately
    md = feat["merge_deep"]
    md_med = float(np.median(md[wf])) if np.any(wf) else 1.0
    md_ratio = md / max(md_med, 1e-6)
    trough_prior = sigmoid((0.60 - md_ratio) / 0.12)
    trough_prior = barrier_blur(trough_prior, water, max(1.0, 0.15 * float(feat["w_chart"]) / float(feat["dx"])))
    ch_signal = np.maximum(tn1, 0.85 * tn2)
    q_channel = (sigmoid((ch_signal - 0.30) / 0.15) * (0.35 + 0.65 * trough_prior)
                 * (1.0 - q_pit)) * water

    # broad basin/bay: deep broad anomaly, or broad shallow anomaly when charted coast/land is
    # present (coastal embayment); channel and pit suppressed
    deep_bay = sigmoid((tn1 - 0.25) / 0.15) * sigmoid((tn2 - 0.15) / 0.15)
    d_wall = feat["d_wall"]
    d_land = feat["d_land"]
    d_bar = np.minimum(np.where(np.isfinite(d_wall), d_wall, 1e9),
                       np.where(np.isfinite(d_land), d_land, 1e9))
    coastal = (d_bar < 4.0 * float(feat["w_chart"])).astype(np.float64)
    broad_abs = sigmoid((np.abs(tn1) - 0.25) / 0.15) * sigmoid((np.abs(tn2) - 0.15) / 0.15)
    q_bay = (np.maximum(deep_bay, broad_abs * coastal)
             * (1.0 - 0.50 * q_channel) * (1.0 - q_pit)) * water

    q_wall = feat["q_wall"]
    steep = feat["steep_fill"]
    q_shelf = (sigmoid((0.006 - steep) / 0.0025) * (1.0 - q_wall)) * water

    suppress = np.maximum.reduce([q_bay, q_pit, q_channel, q_bank])
    q_slope = (sigmoid((steep - 0.005) / 0.003) * (1.0 - 0.95 * suppress)) * water

    return {
        "shelf": np.clip(q_shelf, 0.0, 1.0),
        "slope": np.clip(q_slope, 0.0, 1.0),
        "channel": np.clip(q_channel, 0.0, 1.0),
        "pit": np.clip(q_pit, 0.0, 1.0),
        "bank": np.clip(q_bank, 0.0, 1.0),
        "bay": np.clip(q_bay, 0.0, 1.0),
        "wall": np.clip(q_wall, 0.0, 1.0),
    }
