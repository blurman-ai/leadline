#!/usr/bin/env python3
"""#237 battery_v2: synthetic closed + final_blind scenes from CLASS_SPEC_237.md.

Generator only: builds dense analytic depth grids per class spec, converts them through the real
chart pipeline (grid_to_chart -> sanitize -> regions_bench TSV) via S237/make_limit_controls.build.
Truth (mask, axes, NaN geometry) comes from the analytic construction and is stored in the manifest;
all drawing parameters are stored in params.json next to each manifest so validate_battery_v2.py can
reconstruct the analytic grid exactly.

Sets: closed/ (3 scenes per class P1..N4) and final_blind/ (2 scenes per class), fixed seed per set.
"""
import json
import math
import random
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
S237 = HERE.parent
S236 = S237.parent / 'S236'
sys.path.insert(0, str(S236))
sys.path.insert(0, str(S237))
import make_axis_controls as M      # noqa: E402  (grid helpers, seg_dist, beziers, chart sanitize)
import make_limit_controls as L     # noqa: E402  (build(): grid -> chart -> TSV, snd_drop, nan_pred)

CLASSES = ['P1', 'P2', 'P3', 'P4', 'N1', 'N2', 'N3', 'N4']
CLOSED_PER_CLASS = 3
BLIND_PER_CLASS = 2
SHAPE_POOLS = {
    'P1': ['straight', 'bent', 'branch'],
    'P2': ['straight', 'bent', 'branch'],
    'P3': ['straight', 'bent'],
    'P4': ['straight', 'bent', 'branch'],
}


# ---------------------------------------------------------------- geometry helpers

def polyline_len(pts):
    pts = np.asarray(pts, float)
    return float(np.sum(np.linalg.norm(np.diff(pts, axis=0), axis=1)))


def point_at_frac(pts, f):
    """Point and local direction (rad) at arc-length fraction f of a polyline."""
    pts = np.asarray(pts, float)
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    cum = np.concatenate([[0.0], np.cumsum(seg)])
    s = f * cum[-1]
    i = min(int(np.searchsorted(cum, s, 'right')) - 1, len(pts) - 2)
    t = (s - cum[i]) / seg[i] if seg[i] > 0 else 0.0
    p = pts[i] + t * (pts[i + 1] - pts[i])
    d = pts[i + 1] - pts[i]
    return (float(p[0]), float(p[1])), math.atan2(d[1], d[0])


def ray_box_len(p, th, margin, Ww, Hw):
    ux, uy = math.cos(th), math.sin(th)
    t = 1e18
    if ux > 1e-9:
        t = min(t, (Ww - margin - p[0]) / ux)
    if ux < -1e-9:
        t = min(t, (margin - p[0]) / ux)
    if uy > 1e-9:
        t = min(t, (Hw - margin - p[1]) / uy)
    if uy < -1e-9:
        t = min(t, (margin - p[1]) / uy)
    return max(t, 0.0)


def self_clear(pts, width):
    """Non-adjacent parts of the polyline stay >= 2.4*width apart (banks stay clean)."""
    pts = np.asarray(pts, float)
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    cum = np.concatenate([[0.0], np.cumsum(seg)])
    mind = 2.4 * width
    n = len(pts)
    for i in range(n):
        for j in range(i + 1, n):
            if cum[j] - cum[i] > 1.5 * width and np.hypot(*(pts[j] - pts[i])) < mind:
                return False
    return True


# ---------------------------------------------------------------- parameter drawing

def draw_grid(rng):
    dx = round(rng.uniform(10.0, 20.0) * 2) / 2
    nx = rng.randint(120, 200)
    ny = rng.randint(120, 200)
    return dx, nx, ny


def draw_tilt(rng, mag):
    a = rng.uniform(0, 2 * math.pi)
    return [mag * math.cos(a), mag * math.sin(a)]


def draw_axis_geom(rng, Ww, Hw, dx, width, shape, margin, need, wmin_branch=80.0):
    """Returns list of axis dicts {points(np), } or None. need = min polyline length."""
    def rp():
        return (rng.uniform(margin, Ww - margin), rng.uniform(margin, Hw - margin))

    if shape == 'straight':
        for _ in range(400):
            p0, p1 = rp(), rp()
            if math.dist(p0, p1) >= need:
                return [np.array([p0, p1])]
        return None
    if shape == 'bent':
        for _ in range(400):
            p0, p2 = rp(), rp()
            d = math.dist(p0, p2)
            if d < 0.78 * need:
                continue
            mid = ((p0[0] + p2[0]) / 2, (p0[1] + p2[1]) / 2)
            perp = (-(p2[1] - p0[1]) / d, (p2[0] - p0[0]) / d)
            off = rng.choice([-1.0, 1.0]) * rng.uniform(0.15, 0.35) * d
            p1 = (mid[0] + perp[0] * off, mid[1] + perp[1] * off)
            if not (margin <= p1[0] <= Ww - margin and margin <= p1[1] <= Hw - margin):
                continue
            pts = M.quad_bezier(p0, p1, p2, n=33)
            if polyline_len(pts) < need or not self_clear(pts, width):
                continue
            return [pts]
        return None
    if shape == 'branch':
        for _ in range(150):
            main = draw_axis_geom(rng, Ww, Hw, dx, width, rng.choice(['straight', 'bent']),
                                  margin, need)
            if main is None:
                continue
            mpts = main[0]
            tf = rng.uniform(0.3, 0.6)
            pj, th = point_at_frac(mpts, tf)
            wb = rng.uniform(max(wmin_branch, 0.5 * width), min(width, 0.8 * width))
            dev = math.radians(rng.choice([-1.0, 1.0]) * rng.uniform(35.0, 70.0))
            thb = th + dev
            Lmax = ray_box_len(pj, thb, margin, Ww, Hw)
            if Lmax < 6.4 * wb:
                if Lmax / 6.6 < wmin_branch:
                    continue
                wb = max(wmin_branch, Lmax / 6.6)
                if wb > width or Lmax < 6.4 * wb:
                    continue
            Lb = Lmax * rng.uniform(0.85, 0.97)
            p_end = (pj[0] + math.cos(thb) * Lb, pj[1] + math.sin(thb) * Lb)
            bend = rng.uniform(-0.12, 0.12) * Lb
            pm = (pj[0] + math.cos(thb) * Lb * 0.5 - math.sin(thb) * bend,
                  pj[1] + math.sin(thb) * Lb * 0.5 + math.cos(thb) * bend)
            bpts = M.quad_bezier(pj, pm, p_end, n=25)
            if polyline_len(bpts) < 6.25 * wb:
                continue
            return [mpts, bpts, wb]
        return None
    raise ValueError(shape)


def draw_channel(rng, cls, shape_pool):
    """Draw a P-class scene parameter dict, or None to retry."""
    dx, nx, ny = draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    shape = rng.choice(shape_pool)
    margin0 = max(3 * dx, 0.07 * min(Ww, Hw))
    chord0 = math.hypot(Ww - 2 * margin0, Hw - 2 * margin0)
    if cls == 'P3':
        wmin = max(50.0, 3.2 * dx)
        wmax = min(120.0, chord0 / 6.6)
    else:
        wmin = 100.0 if shape == 'branch' else 80.0
        wmax = min(250.0, chord0 / 6.6)
    if wmax < wmin:
        return None
    width = rng.uniform(wmin, wmax)
    if cls == 'P3':
        rel = rng.uniform(1.2, 2.0)
    elif shape == 'branch':
        rel = rng.uniform(4.5, 10.0)
    else:
        rel = rng.uniform(3.0, 10.0)
    margin = max(margin0, 0.78 * width)
    if math.hypot(Ww - 2 * margin, Hw - 2 * margin) < 6.35 * width:
        return None
    geom = draw_axis_geom(rng, Ww, Hw, dx, width, shape, margin, 6.25 * width)
    if geom is None:
        return None
    if shape == 'branch':
        axes_pts, wb = [geom[0], geom[1]], geom[2]
        widths = [width, wb]
        reliefs = [rel, rel * rng.uniform(0.55, 0.75)]
    else:
        axes_pts, widths, reliefs = geom, [width], [rel]
    axes = []
    for pts, w, r in zip(axes_pts, widths, reliefs):
        hb = w * rng.uniform(0.2, 0.35)
        sl = r / (0.5 * w - hb)
        axes.append({'points': [[float(q[0]), float(q[1])] for q in pts],
                     'width_m': round(w, 2), 'relief': round(r, 3),
                     'hb': round(hb, 2), 'sl': round(sl, 4)})
    # tilt: small enough that floor stays deeper than both banks everywhere
    off_max = 0.5 * width + max(1.5 * dx, 0.15 * width)
    tilt_cap = min(0.0012, 0.12 * rel / (2 * off_max))
    tilt = draw_tilt(rng, rng.uniform(0.0002, tilt_cap))
    diag = math.hypot(Ww, Hw)
    if cls == 'P3':
        hi = min(1.0, 2.8 - rel - abs(tilt[0]) * Ww - abs(tilt[1]) * Hw)
        if hi < -0.4:
            return None
        base0 = rng.uniform(-0.5, hi)
    else:
        base0 = rng.uniform(6.0, 10.0)
    # open end: basin at the deeper axis end, amp < relief so the floor stays deeper
    p_end0 = axes[0]['points'][0]
    p_end1 = axes[0]['points'][-1]
    b0 = base0 + tilt[0] * p_end0[0] + tilt[1] * p_end0[1]
    b1 = base0 + tilt[0] * p_end1[0] + tilt[1] * p_end1[1]
    ex, ey = (p_end1 if b1 >= b0 else p_end0)
    amp = rng.uniform(0.4, 0.6) * rel
    sigma = rng.uniform(0.12, 0.2) * min(Ww, Hw)
    p = {'class': cls, 'shape': shape, 'nx': nx, 'ny': ny, 'dx': dx,
         'base0': round(base0, 3), 'tilt': [round(t, 6) for t in tilt],
         'axes': axes, 'snd_step': rng.randint(3, 8),
         'end_basin': {'cx': round(ex, 2), 'cy': round(ey, 2),
                       'amp': round(amp, 3), 'sigma': round(sigma, 2)}}
    if cls == 'P4':
        pts = np.asarray(axes[0]['points'], float)
        f = rng.uniform(0.35, 0.65)
        p0, th = point_at_frac(pts, f)
        beta = rng.uniform(40.0, 90.0)
        normal_deg = math.degrees(th) + beta - 90.0
        wb = rng.uniform(50.0, 150.0)
        p['nan_band'] = {'p0': [round(p0[0], 2), round(p0[1], 2)],
                         'normal_deg': round(normal_deg % 360.0, 2),
                         'width_m': round(wb, 2), 'crossing_deg': round(beta, 2)}
    return p


def draw_n1(rng):
    dx, nx, ny = draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    variant = rng.choice(['basin', 'flat', 'tilted'])
    if variant == 'flat':
        tilt = draw_tilt(rng, rng.uniform(0.0008, 0.002))
    elif variant == 'tilted':
        tilt = draw_tilt(rng, rng.uniform(0.002, 0.0035))
    else:
        tilt = draw_tilt(rng, rng.uniform(0.0002, 0.001))
    p = {'class': 'N1', 'variant': variant, 'nx': nx, 'ny': ny, 'dx': dx,
         'base0': round(rng.uniform(5.0, 10.0), 3),
         'tilt': [round(t, 6) for t in tilt], 'snd_step': rng.randint(3, 8)}
    if variant == 'basin':
        p['basin'] = {'cx': round(Ww * rng.uniform(0.4, 0.6), 2),
                      'cy': round(Hw * rng.uniform(0.4, 0.6), 2),
                      'amp': round(rng.uniform(4.0, 9.0), 3),
                      'rx': round(Ww * rng.uniform(0.18, 0.32), 2),
                      'ry': round(Hw * rng.uniform(0.15, 0.3), 2)}
    return p


def draw_n2(rng):
    dx, nx, ny = draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin = max(4 * dx, 0.08 * min(Ww, Hw))
    ratio = rng.uniform(1.0, 10.0)
    amax = 0.5 * min(Ww, Hw) - margin
    if amax < 0.15 * min(Ww, Hw):
        return None
    a = rng.uniform(0.15 * min(Ww, Hw), amax)
    b = a / ratio
    if b < 2.5 * dx:
        b = 2.5 * dx
        ratio = a / b
        if ratio > 10.0:
            return None
    th = math.radians(rng.uniform(0.0, 180.0))
    hx = math.sqrt(a * a * math.cos(th) ** 2 + b * b * math.sin(th) ** 2)
    hy = math.sqrt(a * a * math.sin(th) ** 2 + b * b * math.cos(th) ** 2)
    if Ww - 2 * margin < 2 * hx or Hw - 2 * margin < 2 * hy:
        return None
    cx = rng.uniform(margin + hx, Ww - margin - hx)
    cy = rng.uniform(margin + hy, Hw - margin - hy)
    return {'class': 'N2', 'nx': nx, 'ny': ny, 'dx': dx,
            'base0': round(rng.uniform(6.0, 10.0), 3),
            'tilt': [round(t, 6) for t in draw_tilt(rng, rng.uniform(0.0002, 0.0008))],
            'cx': round(cx, 2), 'cy': round(cy, 2),
            'a': round(a, 2), 'ratio': round(ratio, 3), 'theta_deg': round(math.degrees(th), 2),
            'relief': round(rng.uniform(3.0, 8.0), 3), 'f0': round(rng.uniform(0.35, 0.65), 3),
            'snd_step': rng.randint(3, 8)}


def draw_n3(rng):
    dx, nx, ny = draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin = max(4 * dx, 0.08 * min(Ww, Hw))
    ratio = rng.uniform(3.0, 10.0)
    rxmax = (0.5 * min(Ww, Hw) - margin) / 1.8
    if rxmax < 0.1 * min(Ww, Hw):
        return None
    rx = rng.uniform(0.1 * min(Ww, Hw), rxmax)
    ry = rx / ratio
    if ry < 2.0 * dx:
        return None
    th = math.radians(rng.uniform(0.0, 180.0))
    hx = 1.8 * math.sqrt(rx * rx * math.cos(th) ** 2 + ry * ry * math.sin(th) ** 2)
    hy = 1.8 * math.sqrt(rx * rx * math.sin(th) ** 2 + ry * ry * math.cos(th) ** 2)
    if Ww - 2 * margin < 2 * hx or Hw - 2 * margin < 2 * hy:
        return None
    cx = rng.uniform(margin + hx, Ww - margin - hx)
    cy = rng.uniform(margin + hy, Hw - margin - hy)
    return {'class': 'N3', 'nx': nx, 'ny': ny, 'dx': dx,
            'base0': round(rng.uniform(6.0, 10.0), 3),
            'tilt': [round(t, 6) for t in draw_tilt(rng, rng.uniform(0.0002, 0.0008))],
            'cx': round(cx, 2), 'cy': round(cy, 2),
            'rx': round(rx, 2), 'ratio': round(ratio, 3), 'theta_deg': round(math.degrees(th), 2),
            'relief': round(rng.uniform(3.0, 8.0), 3),
            'snd_step': rng.randint(3, 8)}


def draw_n4(rng):
    dx, nx, ny = draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin = max(4 * dx, 0.08 * min(Ww, Hw))
    k = rng.randint(3, 6)
    D = rng.uniform(150.0, 350.0)
    sf = rng.uniform(1.1, 1.7)
    s = sf * D
    amp_frac = rng.uniform(0.0, 0.06)
    L = (k - 1) * s
    th = rng.uniform(0.0, math.pi)
    ux, uy = math.cos(th), math.sin(th)
    nx_, ny_ = -uy, ux
    amp = amp_frac * L
    # bounding box of centres + D/2 must fit inside margin box
    best = None
    for _ in range(60):
        pts = []
        for i in range(k):
            wobble = amp * math.sin(math.pi * i / max(k - 1, 1))
            pts.append((wobble * nx_, wobble * ny_, i * s))
        xs = [p[2] * ux + p[0] for p in pts]
        ys = [p[2] * uy + p[1] for p in pts]
        w = max(xs) - min(xs) + D
        h = max(ys) - min(ys) + D
        if w <= Ww - 2 * margin and h <= Hw - 2 * margin:
            best = (xs, ys)
            break
    if best is None:
        return None
    xs, ys = best
    # place: shift so bounding box (centres +/- D/2) sits inside margins
    lo_x = margin - (min(xs) - D / 2)
    hi_x = Ww - margin - (max(xs) + D / 2)
    lo_y = margin - (min(ys) - D / 2)
    hi_y = Hw - margin - (max(ys) + D / 2)
    if lo_x > hi_x or lo_y > hi_y:
        return None
    sx0 = rng.uniform(lo_x, hi_x)
    sy0 = rng.uniform(lo_y, hi_y)
    centers = [[round(sx0 + xs[i], 2), round(sy0 + ys[i], 2)] for i in range(k)]
    return {'class': 'N4', 'nx': nx, 'ny': ny, 'dx': dx,
            'base0': round(rng.uniform(6.0, 10.0), 3),
            'tilt': [round(t, 6) for t in draw_tilt(rng, rng.uniform(0.0002, 0.0008))],
            'centers': centers, 'D': round(D, 2), 'spacing_factor': round(sf, 3),
            'relief': round(rng.uniform(3.0, 8.0), 3), 'arc_frac': round(amp_frac, 4),
            'snd_step': rng.randint(3, 8)}


DRAW = {'P1': lambda r: draw_channel(r, 'P1', SHAPE_POOLS['P1']),
        'P2': lambda r: draw_channel(r, 'P2', SHAPE_POOLS['P2']),
        'P3': lambda r: draw_channel(r, 'P3', SHAPE_POOLS['P3']),
        'P4': lambda r: draw_channel(r, 'P4', SHAPE_POOLS['P4']),
        'N1': draw_n1, 'N2': draw_n2, 'N3': draw_n3, 'N4': draw_n4}


# ---------------------------------------------------------------- analytic construction

def construct(p):
    """Rebuild the analytic scene from its params. Returns (z, X, Y, info).

    info: truth mask, per-axis arrays (for positives), feature support (for negatives),
    level band (lo, hi) that must contain >= 2 contour levels.
    """
    cls = p['class']
    nx, ny, dx = p['nx'], p['ny'], p['dx']
    xs = np.arange(nx, dtype=float) * dx
    ys = np.arange(ny, dtype=float) * dx
    X, Y = np.meshgrid(xs, ys)
    base = p['base0'] + p['tilt'][0] * X + p['tilt'][1] * Y
    info = {'base': base}
    mask = np.zeros((ny, nx), bool)
    if cls in ('P1', 'P2', 'P3', 'P4'):
        cut = np.zeros_like(base)
        axes = []
        for a in p['axes']:
            pts = np.asarray(a['points'], float)
            d = M.seg_dist(X, Y, pts)
            c = np.maximum(0.0, a['relief'] - np.maximum(0.0, d - a['hb']) * a['sl'])
            cut = np.maximum(cut, c)
            mask |= c > 0.25 * a['relief']
            axes.append({'points': pts, 'width_m': a['width_m'], 'relief': a['relief'],
                         'support': a['hb'] + a['relief'] / a['sl']})
        z = base + cut
        eb = p['end_basin']
        # opening: the channel end merges into a basin (max, not additive) deeper than ambient
        basin = eb['amp'] * np.exp(-((X - eb['cx']) ** 2 + (Y - eb['cy']) ** 2) / eb['sigma'] ** 2)
        z = base + np.maximum(cut, basin)
        info['axes'] = axes
        info['cut'] = cut
        band = (float(z[mask].min()), float(z[mask].max()))
    elif cls == 'N1':
        if p['variant'] == 'basin':
            b = p['basin']
            z = base + b['amp'] * np.exp(-((X - b['cx']) / b['rx']) ** 2 - ((Y - b['cy']) / b['ry']) ** 2)
        else:
            z = base.copy()
        span = float(z.max() - z.min())
        band = (float(z.min()) + 0.2 * span, float(z.max()) - 0.2 * span)
    elif cls == 'N2':
        th = math.radians(p['theta_deg'])
        Xr = (X - p['cx']) * math.cos(th) + (Y - p['cy']) * math.sin(th)
        Yr = -(X - p['cx']) * math.sin(th) + (Y - p['cy']) * math.cos(th)
        a = p['a']
        b = a / p['ratio']
        e = np.sqrt((Xr / a) ** 2 + (Yr / b) ** 2)
        f0 = p['f0']
        t = np.clip((1.0 - e) / (1.0 - f0), 0.0, 1.0)
        S = np.where(e <= f0, 1.0, t * t * (3.0 - 2.0 * t))
        anom = p['relief'] * S
        z = base + anom
        feat = anom > 0.25 * p['relief']
        info['feat'] = feat
        info['support'] = anom > 0.05 * p['relief']
        band = (float(z[feat].min()), float(z[feat].max()))
    elif cls == 'N3':
        th = math.radians(p['theta_deg'])
        Xr = (X - p['cx']) * math.cos(th) + (Y - p['cy']) * math.sin(th)
        Yr = -(X - p['cx']) * math.sin(th) + (Y - p['cy']) * math.cos(th)
        rx = p['rx']
        ry = rx / p['ratio']
        anom = p['relief'] * np.exp(-(Xr / rx) ** 2 - (Yr / ry) ** 2)
        z = base + anom
        feat = anom > 0.25 * p['relief']
        info['feat'] = feat
        info['support'] = anom > 0.05 * p['relief']
        band = (float(z[feat].min()), float(z[feat].max()))
    elif cls == 'N4':
        R = p['D'] / 2.0
        anom = np.zeros_like(base)
        for cx, cy in p['centers']:
            r2 = ((X - cx) ** 2 + (Y - cy) ** 2) / (R * R)
            anom += p['relief'] * np.clip(1.0 - r2, 0.0, 1.0) ** 0.75
        anom = np.minimum(anom, p['relief'])
        z = base + anom
        feat = anom > 0.25 * p['relief']
        info['feat'] = feat
        info['support'] = anom > 0.05 * p['relief']
        band = (float(z[feat].min()), float(z[feat].max()))
    else:
        raise ValueError(cls)
    info['mask'] = mask
    info['band'] = band
    return z, X, Y, info


def pick_levels(z, band):
    """Nice contour step with >= 2 non-negative levels strictly inside the feature band."""
    zmin, zmax = float(z.min()), float(z.max())
    lo, hi = band
    # effective bounds: levels must be >= 0 and strictly inside the grid's depth range
    lo = max(lo, 0.0, zmin + 0.05)
    hi = min(hi, zmax - 0.05)
    chosen = None
    for step in (5.0, 2.5, 2.0, 1.0, 0.5, 0.25):
        k_lo = math.ceil((lo + 1e-6) / step)
        k_hi = math.floor((hi - 1e-6) / step)
        n_in = k_hi - k_lo + 1
        k0 = math.ceil((zmin + 0.05) / step)
        k1 = math.floor((zmax - 0.05) / step)
        n_tot = k1 - max(k0, 0) + 1
        if n_in >= 2 and n_tot >= 2:
            chosen = step
            break
    if chosen is None:
        chosen = 0.25
    step = chosen
    k0 = max(math.ceil((zmin + 0.05) / step), 0)
    k1 = math.floor((zmax - 0.05) / step)
    levels = [round(k * step, 4) for k in range(k0, k1 + 1)]
    return levels, step


# ---------------------------------------------------------------- scene building

def kind_of(p):
    if p['class'].startswith('P'):
        return 'channel'
    if p['class'] == 'N1':
        return 'basin' if p['variant'] == 'basin' else 'flat'
    return 'basin'


def build_scene(out_dir, name, p):
    z, X, Y, info = construct(p)
    levels, step = pick_levels(z, info['band'])
    axes_meta = []
    if p['class'].startswith('P'):
        axes_meta = [{'points_xy': a['points'], 'width_m': a['width_m']} for a in p['axes']]
    snd_drop = None
    if p['class'] == 'P2':
        axes_pts = [(np.asarray(a['points'], float), 2.0 * a['width_m']) for a in p['axes']]

        def snd_drop(x, y, _ap=axes_pts):
            pt = np.array([[x], [y]], float)
            return any(M.seg_dist(pt[:, 0:1], pt[:, 0:1], pa)[0, 0] <= w2 for pa, w2 in _ap)
    nan_pred = None
    if p['class'] == 'P4':
        nb = p['nan_band']
        ang = math.radians(nb['normal_deg'])
        nvec = (math.cos(ang), math.sin(ang))
        half = nb['width_m'] / 2.0
        p0 = nb['p0']

        def nan_pred(x, y, _n=nvec, _p=p0, _h=half):
            return abs((x - _p[0]) * _n[0] + (y - _p[1]) * _n[1]) <= _h
    L.OUT = out_dir
    entry = L.build(name, kind_of(p), z, p['dx'], info['mask'], levels,
                    axes=axes_meta, snd_step=p['snd_step'], snd_drop=snd_drop, nan_pred=nan_pred)
    man = {'name': entry['name'], 'kind': entry['kind'], 'class': p['class'],
           'nx': entry['nx'], 'ny': entry['ny'], 'dx': entry['dx'],
           'x0': entry['x0'], 'y0': entry['y0'], 'chart': entry['chart'], 'tsv': entry['tsv'],
           'truth_mask': entry['truth_mask'], 'axes': entry['axes']}
    if p['class'] == 'P4':
        man['nan_band'] = p['nan_band']
    return man


NAME_SUFFIX = {'P1': 'ch', 'P2': 'isob', 'P3': 'shal', 'P4': 'gap',
               'N1': 'plain', 'N2': 'pit', 'N3': 'depr', 'N4': 'chain'}


def draw_set(rng, per_class, tag):
    scenes, params = {}, {}
    seen = set()
    for cls in CLASSES:
        k = 0
        tries = 0
        while k < per_class and tries < 600:
            tries += 1
            p = DRAW[cls](rng)
            if p is None:
                continue
            sig = json.dumps(p, sort_keys=True, default=float)
            if sig in seen:
                continue
            seen.add(sig)
            k += 1
            name = f'{cls.lower()}{k}_{NAME_SUFFIX[cls]}_{tag}_dx{p["dx"]:g}'
            print('  building', name, flush=True)
            scenes[name] = p
    return scenes


def write_set(out_dir, per_class, seed, tag):
    out_dir = HERE / out_dir
    out_dir.mkdir(parents=True, exist_ok=True)
    rng = random.Random(seed)
    params = draw_set(rng, per_class, tag)
    man = {'scenes': {}}
    for name, p in params.items():
        man['scenes'][name] = build_scene(out_dir, name, p)
    json.dump(man, open(out_dir / 'manifest.json', 'w'), indent=1)
    json.dump(params, open(out_dir / 'params.json', 'w'), indent=1, default=float)
    print('wrote', out_dir, len(man['scenes']), 'scenes')


def main():
    write_set('closed', CLOSED_PER_CLASS, 23701, 'c')
    write_set('final_blind', BLIND_PER_CLASS, 23702, 'b')


if __name__ == '__main__':
    main()
