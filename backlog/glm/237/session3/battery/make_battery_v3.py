#!/usr/bin/env python3
"""#237 battery_v3: NEW final blind set (final_blind2/) from CLASS_SPEC_237.md.

Generator only. Reuses the battery_v2 helpers (parameter drawing for channels/N1/N3, level
picking, pipeline build via S237/make_limit_controls.build) and adds the harder corners the
orchestrator asked for:

  P1: one branch scene, plus straight and bent
  P2: one wide-and-gentle scene (width >= 200 m, relief <= 4 m)
  P3: one scene near the minimum relief (<= 1.35 m)
  P4: one NaN band crossing at 40-60 deg, one at 80-90 deg
  N2: rectangular, capsule (stadium) and elliptic outlines, aspect up to 10
  N3: aspect 6-10
  N4: Gaussian pits whose rims between neighbours sit only 30-70 % of the relief below the
      floors (minimum-rim corner included)

Fixed seed 23731 (differs from battery_v2 seeds 23701/23702). Output: final_blind2/ with
manifest.json (same format as battery_v2) and params.json (analytic parameters, for
validate_battery_v3.py only).
"""
import json
import math
import random
import shutil
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
S237 = HERE.parent
S236 = S237.parent / 'S236'
sys.path.insert(0, str(S236))
sys.path.insert(0, str(S237))
sys.path.insert(0, str(S237 / 'battery_v2'))
import make_axis_controls as M       # noqa: E402
import make_limit_controls as L      # noqa: E402
import make_battery_v2 as V2         # noqa: E402  (code reuse only)

SEEDS_AND_TAGS = 'declared in SETS below (final_blind2: 23731 frozen, closed_v3: 23751, final_blind3: 23753)'


# ---------------------------------------------------------------- N2 with outline variants

def draw_n2_v3(rng, outline, rlo, rhi):
    """Closed flat-bottom pit with elliptic / rectangular / capsule outline, aspect in [rlo, rhi]."""
    dx, nx, ny = V2.draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin = max(4 * dx, 0.08 * min(Ww, Hw))
    ratio = rng.uniform(rlo, rhi)
    amax = 0.5 * min(Ww, Hw) - margin
    if amax < 0.15 * min(Ww, Hw):
        return None
    a = rng.uniform(0.15 * min(Ww, Hw), amax)      # semi-major extent
    b = a / ratio                                   # semi-minor extent
    if b < 2.5 * dx:
        b = 2.5 * dx
        ratio = a / b
        if ratio > rhi:
            return None
    if outline == 'capsule' and a - b < 0.5 * b:
        return None
    th = math.radians(rng.uniform(0.0, 180.0))
    c, s = abs(math.cos(th)), abs(math.sin(th))
    if outline == 'rect':
        hx, hy = a * c + b * s, a * s + b * c
    elif outline == 'capsule':
        hx, hy = a * c + b * s, a * s + b * c       # capsule extent == bounding rect extent
    else:
        hx = math.sqrt((a * c) ** 2 + (b * s) ** 2)
        hy = math.sqrt((a * s) ** 2 + (b * c) ** 2)
    if Ww - 2 * margin < 2 * hx or Hw - 2 * margin < 2 * hy:
        return None
    cx = rng.uniform(margin + hx, Ww - margin - hx)
    cy = rng.uniform(margin + hy, Hw - margin - hy)
    return {'class': 'N2', 'outline': outline, 'nx': nx, 'ny': ny, 'dx': dx,
            'base0': round(rng.uniform(6.0, 10.0), 3),
            'tilt': [round(t, 6) for t in V2.draw_tilt(rng, rng.uniform(0.0002, 0.0008))],
            'cx': round(cx, 2), 'cy': round(cy, 2),
            'a': round(a, 2), 'ratio': round(ratio, 3), 'theta_deg': round(math.degrees(th), 2),
            'relief': round(rng.uniform(3.0, 8.0), 3), 'f0': round(rng.uniform(0.35, 0.65), 3),
            'snd_step': rng.randint(3, 8)}


def construct_n2(p, base, X, Y):
    th = math.radians(p['theta_deg'])
    Xr = (X - p['cx']) * math.cos(th) + (Y - p['cy']) * math.sin(th)
    Yr = -(X - p['cx']) * math.sin(th) + (Y - p['cy']) * math.cos(th)
    a, b = p['a'], p['a'] / p['ratio']
    outline = p['outline']
    if outline == 'ell':
        e = np.sqrt((Xr / a) ** 2 + (Yr / b) ** 2)
    elif outline == 'rect':
        qx, qy = np.abs(Xr) - a, np.abs(Yr) - b
        d = np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0)) + np.minimum(np.maximum(qx, qy), 0.0)
        e = 1.0 + d / b
    elif outline == 'capsule':
        R = b
        Lc = a - R
        d = np.hypot(np.maximum(np.abs(Xr) - Lc, 0.0), Yr) - R
        e = 1.0 + d / R
    else:
        raise ValueError(outline)
    f0 = p['f0']
    t = np.clip((1.0 - e) / (1.0 - f0), 0.0, 1.0)
    S = np.where(e <= f0, 1.0, t * t * (3.0 - 2.0 * t))
    anom = p['relief'] * S
    z = base + anom
    return z, anom


# ---------------------------------------------------------------- N4 pit chain, minimum-rim corner

def draw_n4_v3(rng, diff_lo, diff_hi):
    """Gaussian pits along a straight/gently curved line; rim below floors by diff*relief."""
    dx, nx, ny = V2.draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin = max(4 * dx, 0.08 * min(Ww, Hw))
    k = rng.randint(3, 6)
    D = rng.uniform(150.0, 350.0)
    sf = rng.uniform(1.1, 1.7)
    diff = rng.uniform(diff_lo, diff_hi)
    kk = -math.log((1.0 - diff) / 2.0) / (sf * sf)   # exp(-kk*sf^2) = (1-diff)/2 per pit at rim
    R = D / 2.0
    Reff = R * (math.sqrt(3.0 / kk) + 0.5)           # support radius (~5 % level) plus slack
    s = sf * D
    L = (k - 1) * s
    if L + 2 * Reff > math.hypot(Ww - 2 * margin, Hw - 2 * margin):
        return None
    amp_frac = rng.uniform(0.0, 0.06)
    th = rng.uniform(0.0, math.pi)
    ux, uy = math.cos(th), math.sin(th)
    nx_, ny_ = -uy, ux
    amp = amp_frac * L
    pts = []
    for i in range(k):
        wobble = amp * math.sin(math.pi * i / max(k - 1, 1))
        pts.append((wobble * nx_, wobble * ny_, i * s))
    xs = [p[2] * ux + p[0] for p in pts]
    ys = [p[2] * uy + p[1] for p in pts]
    w = max(xs) - min(xs) + 2 * Reff
    h = max(ys) - min(ys) + 2 * Reff
    if w > Ww - 2 * margin or h > Hw - 2 * margin:
        return None
    lo_x = margin - (min(xs) - Reff)
    hi_x = Ww - margin - (max(xs) + Reff)
    lo_y = margin - (min(ys) - Reff)
    hi_y = Hw - margin - (max(ys) + Reff)
    if lo_x > hi_x or lo_y > hi_y:
        return None
    sx0 = rng.uniform(lo_x, hi_x)
    sy0 = rng.uniform(lo_y, hi_y)
    centers = [[round(sx0 + xs[i], 2), round(sy0 + ys[i], 2)] for i in range(k)]
    return {'class': 'N4', 'nx': nx, 'ny': ny, 'dx': dx,
            'base0': round(rng.uniform(6.0, 10.0), 3),
            'tilt': [round(t, 6) for t in V2.draw_tilt(rng, rng.uniform(0.0002, 0.0008))],
            'centers': centers, 'D': round(D, 2), 'spacing_factor': round(sf, 3),
            'relief': round(rng.uniform(3.0, 8.0), 3), 'arc_frac': round(amp_frac, 4),
            'k_g': round(kk, 5), 'rim_diff_target': round(diff, 4),
            'snd_step': rng.randint(3, 8)}


def construct_n4(p, base, X, Y):
    R = p['D'] / 2.0
    anom = np.zeros_like(base)
    for cx, cy in p['centers']:
        r2 = ((X - cx) ** 2 + (Y - cy) ** 2) / (R * R)
        anom += p['relief'] * np.exp(-p['k_g'] * r2)
    z = base + anom
    return z, anom


# ---------------------------------------------------------------- channels, open by construction

def draw_channel_v3(rng, cls, shape_pool, open_kind):
    """P-class scene whose main axis is open at one end by construction.

    open_kind='exit':  the main axis is extended past the grid border; the stored (manifest)
                       polyline is clipped at the border, so the end is on the border.
    open_kind='basin': the channel ends in an elongated Gaussian basin centred 1.5 widths
                       OUTSIDE the end, amp 1.5-1.8 x relief, so the depth at the junction and
                       for >= 2 widths beyond never drops below the floor depth at the end.
    """
    dx, nx, ny = V2.draw_grid(rng)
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
    geom = V2.draw_axis_geom(rng, Ww, Hw, dx, width, shape, margin, 6.25 * width)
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
    off_max = 0.5 * width + max(1.5 * dx, 0.15 * width)
    tilt_cap = min(0.0012, 0.12 * rel / (2 * off_max))
    tilt = V2.draw_tilt(rng, rng.uniform(0.0002, tilt_cap))
    if cls == 'P3':
        hi = min(1.0, 2.8 - rel - abs(tilt[0]) * Ww - abs(tilt[1]) * Hw)
        if hi < -0.4:
            return None
        base0 = rng.uniform(-0.5, hi)
    else:
        base0 = rng.uniform(6.0, 10.0)
    # open end on the main axis: deeper end for the basin, random end for the exit
    mpts = np.asarray(axes[0]['points'], float)
    b0 = base0 + tilt[0] * mpts[0][0] + tilt[1] * mpts[0][1]
    b1 = base0 + tilt[0] * mpts[-1][0] + tilt[1] * mpts[-1][1]
    idx = (1 if b1 >= b0 else 0) if open_kind == 'basin' else rng.choice([0, 1])
    E = mpts[idx]
    Nb = mpts[idx + 1] if idx == 0 else mpts[idx - 1]
    outward = E - Nb
    outward = outward / np.linalg.norm(outward)
    Wg, Hg = (nx - 1) * dx, (ny - 1) * dx
    p = {'class': cls, 'shape': shape, 'open_kind': open_kind, 'nx': nx, 'ny': ny, 'dx': dx,
         'base0': round(base0, 3), 'tilt': [round(t, 6) for t in tilt],
         'axes': axes, 'snd_step': rng.randint(3, 8), 'end_basin': None}
    if open_kind == 'exit':
        th = math.atan2(outward[1], outward[0])
        tb = V2.ray_box_len((float(E[0]), float(E[1])), th, 0.0, Wg, Hg)
        text = tb + 2.5 * width
        E2 = E + outward * text
        samples = np.array([E + outward * (text * f) for f in np.linspace(0.05, 1.0, 12)])
        # clearance of the extension against non-adjacent parts of the main axis
        seg = np.linalg.norm(np.diff(mpts, axis=0), axis=1)
        cum = np.concatenate([[0.0], np.cumsum(seg)])
        arc_from_E = cum if idx == 1 else cum[-1] - cum
        far = mpts[arc_from_E > 1.2 * width]
        if len(far) >= 2 and float(M.seg_dist(samples[:, 0], samples[:, 1], far).min()) < 2.4 * width:
            return None
        # clearance against the branch
        if shape == 'branch':
            bpts = np.asarray(axes[1]['points'], float)
            if float(M.seg_dist(samples[:, 0], samples[:, 1], bpts).min()) < 2.4 * width:
                return None
        border_pt = E + outward * tb
        if idx == 0:
            axes[0]['points'] = np.vstack([E2[None], mpts]).tolist()
            axes[0]['points_stored'] = np.vstack([border_pt[None], mpts]).tolist()
        else:
            axes[0]['points'] = np.vstack([mpts, E2[None]]).tolist()
            axes[0]['points_stored'] = np.vstack([mpts, border_pt[None]]).tolist()
    else:
        amp = rng.uniform(1.5, 1.8) * rel
        dc = 1.5 * width
        p['end_basin'] = {
            'cx': round(float(E[0] + outward[0] * dc), 2),
            'cy': round(float(E[1] + outward[1] * dc), 2),
            'amp': round(amp, 3), 'sa': round(2.6 * width, 2), 'sp': round(1.2 * width, 2),
            'ux': round(float(outward[0]), 6), 'uy': round(float(outward[1]), 6)}
    if cls == 'P4':
        pts = np.asarray(axes[0]['points'], float)
        f = rng.uniform(0.35, 0.65)
        p0, th = V2.point_at_frac(pts, f)
        beta = rng.uniform(40.0, 90.0)
        normal_deg = math.degrees(th) + beta - 90.0
        wb = rng.uniform(50.0, 150.0)
        p['nan_band'] = {'p0': [round(p0[0], 2), round(p0[1], 2)],
                         'normal_deg': round(normal_deg % 360.0, 2),
                         'width_m': round(wb, 2), 'crossing_deg': round(beta, 2)}
    return p


def construct_p(p):
    """Analytic construction of P-class scenes (own version: elongated end basin)."""
    nx, ny, dx = p['nx'], p['ny'], p['dx']
    X, Y = np.meshgrid(np.arange(nx, dtype=float) * dx, np.arange(ny, dtype=float) * dx)
    base = p['base0'] + p['tilt'][0] * X + p['tilt'][1] * Y
    cut = np.zeros_like(base)
    mask = np.zeros((ny, nx), bool)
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
    eb = p.get('end_basin')
    if eb:
        u = (X - eb['cx']) * eb['ux'] + (Y - eb['cy']) * eb['uy']
        v = -(X - eb['cx']) * eb['uy'] + (Y - eb['cy']) * eb['ux']
        basin = eb['amp'] * np.exp(-(u / eb['sa']) ** 2 - (v / eb['sp']) ** 2)
        z = base + np.maximum(cut, basin)
    info = {'base': base, 'mask': mask, 'axes': axes, 'cut': cut,
            'band': (float(z[mask].min()), float(z[mask].max()))}
    return z, X, Y, info


# ---------------------------------------------------------------- unified construction

def construct_v3(p):
    cls = p['class']
    if cls in ('P1', 'P2', 'P3', 'P4'):
        return construct_p(p)
    if cls in ('N1', 'N3'):
        return V2.construct(p)
    nx, ny, dx = p['nx'], p['ny'], p['dx']
    X, Y = np.meshgrid(np.arange(nx, dtype=float) * dx, np.arange(ny, dtype=float) * dx)
    base = p['base0'] + p['tilt'][0] * X + p['tilt'][1] * Y
    mask = np.zeros((ny, nx), bool)
    info = {'base': base, 'mask': mask}
    if cls == 'N2':
        z, anom = construct_n2(p, base, X, Y)
    elif cls == 'N4':
        z, anom = construct_n4(p, base, X, Y)
    else:
        raise ValueError(cls)
    feat = anom > 0.25 * p['relief']
    info['feat'] = feat
    info['support'] = anom > 0.02 * p['relief']
    info['anom'] = anom
    info['band'] = (float(z[feat].min()), float(z[feat].max())) if feat.any() else (0.0, 1.0)
    return z, X, Y, info


def kind_of(p):
    return V2.kind_of(p)


def build_scene(out_dir, name, p):
    z, X, Y, info = construct_v3(p)
    levels, step = V2.pick_levels(z, info['band'])
    axes_meta = []
    if p['class'].startswith('P'):
        axes_meta = [{'points_xy': a.get('points_stored', a['points']), 'width_m': a['width_m']}
                     for a in p['axes']]
    snd_drop = None
    if p['class'] == 'P2':
        axes_pts = [(np.asarray(a['points'], float), 2.0 * a['width_m']) for a in p['axes']]

        def snd_drop(x, y, _ap=axes_pts):
            return any(float(M.seg_dist(np.array([x]), np.array([y]), pa)[0]) <= w2
                       for pa, w2 in _ap)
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


# ---------------------------------------------------------------- recipes (forced corners)

def channel_recipe(cls, open_kind, pool=None, accept=None):
    def recipe(rng):
        for _ in range(600):
            p = draw_channel_v3(rng, cls, pool if pool else V2.SHAPE_POOLS[cls], open_kind)
            if p is not None and (accept is None or accept(p)):
                return p
        return None
    return recipe


def n2_recipe(outline, rlo, rhi):
    def recipe(rng):
        for _ in range(600):
            p = draw_n2_v3(rng, outline, rlo, rhi)
            if p is not None:
                return p
        return None
    return recipe


def n3_recipe(rng):
    for _ in range(600):
        dx, nx, ny = V2.draw_grid(rng)
        Ww, Hw = nx * dx, ny * dx
        margin = max(4 * dx, 0.08 * min(Ww, Hw))
        ratio = rng.uniform(6.0, 10.0)
        rxmax = (0.5 * min(Ww, Hw) - margin) / 1.8
        if rxmax < 0.1 * min(Ww, Hw):
            continue
        rx = rng.uniform(0.1 * min(Ww, Hw), rxmax)
        ry = rx / ratio
        if ry < 2.0 * dx:
            continue
        th = math.radians(rng.uniform(0.0, 180.0))
        hx = 1.8 * math.sqrt(rx * rx * math.cos(th) ** 2 + ry * ry * math.sin(th) ** 2)
        hy = 1.8 * math.sqrt(rx * rx * math.sin(th) ** 2 + ry * ry * math.cos(th) ** 2)
        if Ww - 2 * margin < 2 * hx or Hw - 2 * margin < 2 * hy:
            continue
        cx = rng.uniform(margin + hx, Ww - margin - hx)
        cy = rng.uniform(margin + hy, Hw - margin - hy)
        return {'class': 'N3', 'nx': nx, 'ny': ny, 'dx': dx,
                'base0': round(rng.uniform(6.0, 10.0), 3),
                'tilt': [round(t, 6) for t in V2.draw_tilt(rng, rng.uniform(0.0002, 0.0008))],
                'cx': round(cx, 2), 'cy': round(cy, 2),
                'rx': round(rx, 2), 'ratio': round(ratio, 3),
                'theta_deg': round(math.degrees(th), 2),
                'relief': round(rng.uniform(3.0, 8.0), 3),
                'snd_step': rng.randint(3, 8)}
    return None


def n4_recipe(diff_lo, diff_hi):
    def recipe(rng):
        for _ in range(600):
            p = draw_n4_v3(rng, diff_lo, diff_hi)
            if p is not None:
                return p
        return None
    return recipe


def n1_recipe(variant):
    def recipe(rng):
        for _ in range(600):
            p = V2.draw_n1(rng)
            if p is not None and p['variant'] == variant:
                return p
        return None
    return recipe


def p4_band(beta_lo, beta_hi):
    return lambda p: beta_lo <= p['nan_band']['crossing_deg'] <= beta_hi


RECIPES = {
    'P1': [channel_recipe('P1', 'basin', pool=['branch']),
           channel_recipe('P1', 'exit', pool=['straight']),
           channel_recipe('P1', 'basin', pool=['bent'])],
    'P2': [channel_recipe('P2', 'exit', pool=['straight', 'bent'],
                          accept=lambda p: p['axes'][0]['width_m'] >= 200.0
                          and p['axes'][0]['relief'] <= 4.0),
           channel_recipe('P2', 'basin'),
           channel_recipe('P2', 'exit', pool=['branch'])],
    'P3': [channel_recipe('P3', 'basin', accept=lambda p: p['axes'][0]['relief'] <= 1.35),
           channel_recipe('P3', 'exit'),
           channel_recipe('P3', 'basin')],
    'P4': [channel_recipe('P4', 'exit', accept=p4_band(40.0, 60.0)),
           channel_recipe('P4', 'basin', accept=p4_band(80.0, 90.0)),
           channel_recipe('P4', 'exit')],
    'N1': [n1_recipe('basin'), n1_recipe('tilted'), n1_recipe('flat')],
    'N2': [n2_recipe('rect', 6.0, 10.0),
           n2_recipe('capsule', 2.5, 6.0),
           n2_recipe('ell', 8.0, 10.0)],
    'N3': [n3_recipe, n3_recipe, n3_recipe],
    'N4': [n4_recipe(0.30, 0.36), n4_recipe(0.36, 0.50), n4_recipe(0.50, 0.70)],
}

NAME_SUFFIX = V2.NAME_SUFFIX

SETS = {
    # final_blind2 was built with the old weak-openness code; it must not be rebuilt.
    'final_blind2': {'seed': 23731, 'tag': 'fb2', 'exclude': [], 'frozen': True},
    'closed_v3': {'seed': 23751, 'tag': 'cv3', 'exclude': ['final_blind2']},
    'final_blind3': {'seed': 23753, 'tag': 'fb3', 'exclude': ['final_blind2', 'closed_v3']},
}


def write_set(set_name):
    cfg = SETS[set_name]
    if cfg.get('frozen'):
        raise RuntimeError(f'{set_name} is frozen; refusing to rebuild')
    out_dir = HERE / set_name
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    rng = random.Random(cfg['seed'])
    seen = set()
    for other in cfg['exclude']:
        prev = json.load(open(HERE / other / 'params.json'))
        for q in prev.values():
            seen.add(json.dumps(q, sort_keys=True, default=float))
    params = {}
    for cls in V2.CLASSES:
        for k, recipe in enumerate(RECIPES[cls], start=1):
            p = None
            for _ in range(20):
                cand = recipe(rng)
                if cand is None:
                    continue
                sig = json.dumps(cand, sort_keys=True, default=float)
                if sig in seen:
                    continue
                seen.add(sig)
                p = cand
                break
            if p is None:
                raise RuntimeError(f'no scene for {cls}#{k}')
            name = f'{cls.lower()}{k}_{NAME_SUFFIX[cls]}_{cfg["tag"]}_dx{p["dx"]:g}'
            print('  building', name, flush=True)
            params[name] = p
    man = {'scenes': {}}
    for name, p in params.items():
        man['scenes'][name] = build_scene(out_dir, name, p)
    json.dump(man, open(out_dir / 'manifest.json', 'w'), indent=1)
    json.dump(params, open(out_dir / 'params.json', 'w'), indent=1, default=float)
    print('wrote', out_dir, len(man['scenes']), 'scenes')


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: make_battery_v3.py <set> ... (closed_v3 | final_blind3)')
    for set_name in sys.argv[1:]:
        write_set(set_name)


if __name__ == '__main__':
    main()
