#!/usr/bin/env python3
"""#237 source-observation evidence for channel axis sections (orchestrator diagnostic).

Reads only META/CONTOUR/SOUNDING from a sanitized chart. For an axis section at point p with unit
tangent t, normal n and corridor width w, reports chart soundings and source isobath crossings in
the transverse box |s| <= 1.5 w, |u| <= a.
"""
import numpy as np


def load_sources(chart_path):
    import sys
    from pathlib import Path
    here = Path(__file__).resolve().parent
    sys.path.insert(0, str(here.parent / 'F20' / 'F18' / 'rA'))
    from chartio import parse_chart
    c = parse_chart(str(chart_path))
    sx, sy, ox, oy = c['scaleX'], c['scaleY'], c['ox'], c['oy']
    snd = np.array([(ox + x / sx, oy + y / sy, d) for x, y, d in c['soundings']], float).reshape(-1, 3)
    A, B, L = [], [], []
    for lev, segs in c['contours']:
        for ax, ay, bx, by in segs:
            A.append((ox + ax / sx, oy + ay / sy)); B.append((ox + bx / sx, oy + by / sy)); L.append(float(lev))
    A = np.array(A, float).reshape(-1, 2); B = np.array(B, float).reshape(-1, 2); L = np.array(L, float)
    return dict(snd=snd, A=A, B=B, L=L)


def line_crossings(src, p, nvec, hs):
    """Isobath crossings of segment p + s*nvec, |s|<=hs. Returns arrays (s, level)."""
    A, B, L = src['A'], src['B'], src['L']
    if len(A) == 0:
        return np.zeros(0), np.zeros(0)
    q0 = p - hs * nvec; q1 = p + hs * nvec
    lo = np.minimum(q0, q1); hi = np.maximum(q0, q1)
    m = ((np.minimum(A[:, 0], B[:, 0]) <= hi[0]) & (np.maximum(A[:, 0], B[:, 0]) >= lo[0]) &
         (np.minimum(A[:, 1], B[:, 1]) <= hi[1]) & (np.maximum(A[:, 1], B[:, 1]) >= lo[1]))
    if not m.any():
        return np.zeros(0), np.zeros(0)
    a = A[m]; b = B[m]; lev = L[m]
    v = b - a
    den = nvec[0] * v[:, 1] - nvec[1] * v[:, 0]
    ok = np.abs(den) > 1e-12
    w = a - p
    with np.errstate(divide='ignore', invalid='ignore'):
        s = (w[:, 0] * v[:, 1] - w[:, 1] * v[:, 0]) / den
        u = (w[:, 0] * nvec[1] - w[:, 1] * nvec[0]) / den
    ok &= (u >= 0) & (u <= 1) & (np.abs(s) <= hs)
    return s[ok], lev[ok]


def box_soundings(src, p, t, nvec, hs, a):
    snd = src['snd']
    if len(snd) == 0:
        return np.zeros(0), np.zeros(0), np.zeros(0)
    q = snd[:, :2] - p
    ss = q @ nvec; uu = q @ t
    m = (np.abs(ss) <= hs) & (np.abs(uu) <= a)
    return ss[m], uu[m], snd[m, 2]
