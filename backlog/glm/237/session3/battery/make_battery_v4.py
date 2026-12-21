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

Sets (SETS dict): final_blind2 (frozen, weak-openness legacy), closed_v3 / final_blind3 (frozen,
strong openness), closed_v4 / final_blind4 (current: strong openness + P5 sounding-only channel
and the N2 no-isobath corner from the extended CLASS_SPEC_237). Each set writes manifest.json
(same format as battery_v2, plus class and P4 NaN geometry) and params.json (analytic
parameters, for validate_battery_v3.py only).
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

def draw_n2_v3(rng, outline, rlo, rhi, no_isobath=False):
    """Closed flat-bottom pit with elliptic / rectangular / capsule outline, aspect in [rlo, rhi].

    no_isobath=True: small pit on a steeper plane so the level picker can keep every contour
    out of the pit support (interval coarser than the pit relief; pit visible only through
    soundings and the TIN)."""
    dx, nx, ny = V2.draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin = max(4 * dx, 0.08 * min(Ww, Hw))
    ratio = rng.uniform(rlo, rhi)
    relief = rng.uniform(3.0, 8.0)
    if no_isobath:
        E = min(Ww, Hw)
        a = rng.uniform(0.06, 0.09) * E               # small support keeps the level gap wide
        b = a / ratio
        if b < 2.5 * dx:
            return None
        # floor stays flat: tilt across the pit <= 0.25 x relief
        t = min(0.006, 0.125 * relief / a) * rng.uniform(0.85, 1.0)
        tilt = V2.draw_tilt(rng, t)
        base0 = rng.uniform(6.0, 10.0)
    else:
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
        tilt = V2.draw_tilt(rng, rng.uniform(0.0002, 0.0008))
        base0 = rng.uniform(6.0, 10.0)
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
    p = {'class': 'N2', 'outline': outline, 'nx': nx, 'ny': ny, 'dx': dx,
         'base0': round(base0, 3),
         'tilt': [round(t, 6) for t in tilt],
         'cx': round(cx, 2), 'cy': round(cy, 2),
         'a': round(a, 2), 'ratio': round(ratio, 3), 'theta_deg': round(math.degrees(th), 2),
         'relief': round(relief, 3), 'f0': round(rng.uniform(0.35, 0.65), 3),
         'snd_step': rng.randint(3, 8)}
    if no_isobath:
        p['no_isobath'] = True
    return p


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
    p = {'class': cls, 'shape': shape, 'open_kind': open_kind, 'nx': nx, 'ny': ny, 'dx': dx,
         'base0': round(base0, 3), 'tilt': [round(t, 6) for t in tilt],
         'axes': axes, 'snd_step': rng.randint(3, 8), 'end_basin': None}
    if not apply_open_end(rng, p, axes, open_kind, nx, ny, dx):
        return None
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


# ---------------------------------------------------------------- P5 sounding-only channel

def pick_levels_gap(z, forbidden):
    """Uniform level set (interval coarser than the forbidden band width) with NO level inside
    the forbidden z interval, so no contour can enter the region the band was computed over.
    Returns (levels, step)."""
    lo, hi = forbidden
    width = hi - lo
    s = width + max(0.5, 0.1 * width)
    c = 0.5 * (lo + hi)
    zmin, zmax = float(z.min()), float(z.max())
    a, b = zmin + 0.05, zmax - 0.05
    levels = []
    for sgn in (1.0, -1.0):
        k = 0
        while k <= 100:
            lv = c + sgn * (k + 0.5) * s
            if lv > b or lv < a:
                break
            if not (lo - 0.02 <= lv <= hi + 0.02):
                levels.append(round(lv, 4))
            k += 1
    return sorted(levels), s


def draw_p5(rng, open_kind):
    """P5: straight P1-like channel (relief 3-6 m), open at one end, on a plane tilted
    perpendicular to the axis. The axis is pushed toward the deep grid edge, so the whole
    background depth range lies on the shallow side of the corridor and the coarse level set
    (built in build_scene via pick_levels_gap) keeps every contour out of the 2-width corridor
    while leaving open background contour lines on the plane."""
    dx, nx, ny = V2.draw_grid(rng)
    Ww, Hw = nx * dx, ny * dx
    margin0 = max(3 * dx, 0.07 * min(Ww, Hw))
    chord0 = math.hypot(Ww - 2 * margin0, Hw - 2 * margin0)
    wmax = min(250.0, chord0 / 6.6)
    if wmax < 80.0:
        return None
    width = rng.uniform(80.0, wmax)
    rel = rng.uniform(3.0, 6.0)
    margin = max(margin0, 0.78 * width)
    if math.hypot(Ww - 2 * margin, Hw - 2 * margin) < 6.35 * width:
        return None
    geom = V2.draw_axis_geom(rng, Ww, Hw, dx, width, 'straight', margin, 6.25 * width)
    if geom is None:
        return None
    mpts = np.asarray(geom[0], float)
    dvec = mpts[-1] - mpts[0]
    dvec = dvec / np.linalg.norm(dvec)
    nvec = np.array([-dvec[1], dvec[0]])
    mid = 0.5 * (mpts[0] + mpts[-1])
    corners = np.array([[0.0, 0.0], [Ww, 0.0], [0.0, Hw], [Ww, Hw]])
    v_grid = (corners - mid) @ nvec
    Vmin, Vmax = float(v_grid.min()), float(v_grid.max())
    v0 = float((mpts[0] - mid) @ nvec)          # straight axis: constant v
    slack_lo = v0 - Vmin
    slack_hi = Vmax - v0
    keep = max(2.5 * dx, 0.6 * width)

    def _inside_shift(sign):
        # orchestrator fix 2026-12-21: largest shift along sign*nvec that keeps both axis
        # endpoints inside the grid by `keep` (the corner-projection slack can push a rotated
        # axis off the grid -> empty channel mask in construct_p).
        lims = []
        for q in mpts:
            for k, lim in ((0, Ww), (1, Hw)):
                comp = sign * nvec[k]
                if comp > 1e-9:
                    lims.append((lim - keep - q[k]) / comp)
                elif comp < -1e-9:
                    lims.append((q[k] - keep) / -comp)
        return min(lims) if lims else float('inf')
    if slack_lo >= slack_hi:                    # push toward the lo edge, background = hi side
        delta = min(slack_lo - keep, _inside_shift(-1.0))
        if delta < 0:
            return None
        mpts = mpts - delta * nvec
        uvec = nvec                              # background direction
    else:                                        # push toward the hi edge, background = lo side
        delta = min(slack_hi - keep, _inside_shift(1.0))
        if delta < 0:
            return None
        mpts = mpts + delta * nvec
        uvec = -nvec
    # tilt: floor-vs-bank margin >= 0.88 x relief; base shallows toward the background side
    off_val = 0.5 * width + max(2 * dx, 0.2 * width)
    t = (0.12 * rel / off_val) * rng.uniform(0.8, 1.0)
    g = -t * uvec
    gc = (corners @ g)
    base0 = rng.uniform(2.0, 6.0) - float(gc.min())
    hb = width * rng.uniform(0.2, 0.35)
    sl = rel / (0.5 * width - hb)
    axes = [{'points': [[float(q[0]), float(q[1])] for q in mpts],
             'width_m': round(width, 2), 'relief': round(rel, 3),
             'hb': round(hb, 2), 'sl': round(sl, 4)}]
    p = {'class': 'P5', 'shape': 'straight', 'open_kind': open_kind, 'nx': nx, 'ny': ny,
         'dx': dx, 'base0': round(base0, 3), 'tilt': [round(float(g[0]), 6), round(float(g[1]), 6)],
         'axes': axes, 'snd_step': rng.randint(3, 5), 'end_basin': None}
    if not apply_open_end(rng, p, axes, open_kind, nx, ny, dx):
        return None
    return p


def apply_open_end(rng, p, axes, open_kind, nx, ny, dx):
    """Make the main axis open at one end (see draw_channel_v3 docstring). Mutates p/axes."""
    width = axes[0]['width_m']
    rel = axes[0]['relief']
    mpts = np.asarray(axes[0]['points'], float)
    tilt = p['tilt']
    b0 = p['base0'] + tilt[0] * mpts[0][0] + tilt[1] * mpts[0][1]
    b1 = p['base0'] + tilt[0] * mpts[-1][0] + tilt[1] * mpts[-1][1]
    if open_kind == 'basin':
        idx = 1 if b1 >= b0 else 0
    else:
        idx = rng.choice([0, 1])
    E = mpts[idx]
    Nb = mpts[idx + 1] if idx == 0 else mpts[idx - 1]
    outward = E - Nb
    outward = outward / np.linalg.norm(outward)
    Wg, Hg = (nx - 1) * dx, (ny - 1) * dx
    if open_kind == 'exit':
        th = math.atan2(outward[1], outward[0])
        tb = V2.ray_box_len((float(E[0]), float(E[1])), th, 0.0, Wg, Hg)
        text = tb + 2.5 * width
        E2 = E + outward * text
        samples = np.array([E + outward * (text * f) for f in np.linspace(0.05, 1.0, 12)])
        seg = np.linalg.norm(np.diff(mpts, axis=0), axis=1)
        cum = np.concatenate([[0.0], np.cumsum(seg)])
        arc_from_E = cum if idx == 1 else cum[-1] - cum
        far = mpts[arc_from_E > 1.2 * width]
        if len(far) >= 2 and float(M.seg_dist(samples[:, 0], samples[:, 1], far).min()) < 2.4 * width:
            return False
        if p.get('shape') == 'branch':
            bpts = np.asarray(axes[1]['points'], float)
            if float(M.seg_dist(samples[:, 0], samples[:, 1], bpts).min()) < 2.4 * width:
                return False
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
    return True


# ---------------------------------------------------------------- unified construction

def construct_v3(p):
    cls = p['class']
    if cls in ('P1', 'P2', 'P3', 'P4', 'P5'):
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
    """Returns the manifest entry, or None if the level set is infeasible (P5 / N2 no-isobath)."""
    z, X, Y, info = construct_v3(p)
    if p['class'] == 'P5':
        corr = np.zeros(z.shape, bool)
        for a in p['axes']:
            d = M.seg_dist(X, Y, np.asarray(a['points'], float))
            corr |= d <= 2.0 * a['width_m']
        levels, step = pick_levels_gap(z, (float(z[corr].min()), float(z[corr].max())))
        if len(levels) < 2:     # grid_to_chart needs >= 2 levels (orchestrator fix)
            return None
    elif p['class'] == 'N2' and p.get('no_isobath'):
        supp = info['support']
        levels, step = pick_levels_gap(z, (float(z[supp].min()), float(z[supp].max())))
        if len(levels) < 2:     # grid_to_chart needs >= 2 levels (orchestrator fix)
            return None
    else:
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


def n2_recipe(outline, rlo, rhi, no_isobath=False):
    def recipe(rng):
        for _ in range(600):
            p = draw_n2_v3(rng, outline, rlo, rhi, no_isobath=no_isobath)
            if p is not None:
                return p
        return None
    return recipe


def p5_recipe(open_kind):
    def recipe(rng):
        for _ in range(600):
            p = draw_p5(rng, open_kind)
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
    'P5': [p5_recipe('exit'), p5_recipe('basin'), p5_recipe('exit')],
    'N1': [n1_recipe('basin'), n1_recipe('tilted'), n1_recipe('flat')],
    'N2': [n2_recipe('ell', 1.5, 4.0, no_isobath=True),
           n2_recipe('rect', 6.0, 10.0),
           n2_recipe('capsule', 2.5, 6.0)],
    'N3': [n3_recipe, n3_recipe, n3_recipe],
    'N4': [n4_recipe(0.30, 0.36), n4_recipe(0.36, 0.50), n4_recipe(0.50, 0.70)],
}

CLASSES_V3 = ['P1', 'P2', 'P3', 'P4', 'P5', 'N1', 'N2', 'N3', 'N4']

NAME_SUFFIX = dict(V2.NAME_SUFFIX)
NAME_SUFFIX['P5'] = 'snd'

SETS = {
    # final_blind2 was built with the old weak-openness code; it must not be rebuilt.
    'final_blind2': {'seed': 23731, 'tag': 'fb2', 'exclude': [], 'frozen': True},
    'closed_v3': {'seed': 23751, 'tag': 'cv3', 'exclude': ['final_blind2'], 'frozen': True},
    'final_blind3': {'seed': 23753, 'tag': 'fb3', 'exclude': ['final_blind2', 'closed_v3'],
                     'frozen': True},
    'closed_v4': {'seed': 23761, 'tag': 'cv4', 'exclude': ['closed_v3']},
    'final_blind4': {'seed': 23763, 'tag': 'fb4', 'exclude': ['closed_v3', 'closed_v4']},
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
    params, entries = {}, {}
    for cls in CLASSES_V3:
        for k, recipe in enumerate(RECIPES[cls], start=1):
            got = None
            for _ in range(40):
                cand = recipe(rng)
                if cand is None:
                    continue
                sig = json.dumps(cand, sort_keys=True, default=float)
                if sig in seen:
                    continue
                name = f'{cls.lower()}{k}_{NAME_SUFFIX[cls]}_{cfg["tag"]}_dx{cand["dx"]:g}'
                entry = build_scene(out_dir, name, cand)
                if entry is None:       # infeasible level set (P5 / N2 no-isobath): redraw
                    continue
                # orchestrator fix 2026-12-21: reject-and-redraw scenes that fail the set
                # validator (e.g. a P1 that ended up not open), instead of shipping them.
                import validate_battery_v3 as VAL
                VAL.SET = out_dir
                vres = []
                VAL.validate_scene(name, entry, cand, vres)
                if vres[-1][2]:
                    print('  reject', name, vres[-1][2][:2], flush=True)
                    for fp in out_dir.glob(name + '*'):
                        fp.unlink()
                    for fp in out_dir.glob('.' + name + '*'):
                        fp.unlink()
                    continue
                seen.add(sig)
                got = (name, cand, entry)
                break
            if got is None:
                raise RuntimeError(f'no scene for {cls}#{k}')
            print('  built', got[0], flush=True)
            params[got[0]] = got[1]
            entries[got[0]] = got[2]
    man = {'scenes': entries}
    json.dump(man, open(out_dir / 'manifest.json', 'w'), indent=1)
    json.dump(params, open(out_dir / 'params.json', 'w'), indent=1, default=float)
    print('wrote', out_dir, len(man['scenes']), 'scenes')


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: make_battery_v3.py <set> ... (closed_v4 | final_blind4)')
    for set_name in sys.argv[1:]:
        write_set(set_name)


if __name__ == '__main__':
    main()
