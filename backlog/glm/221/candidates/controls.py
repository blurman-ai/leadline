#!/usr/bin/env python3
"""Negative controls: random field, constant smooth field, pure harmonic screened smoothing."""
from __future__ import annotations

import numpy as np

from candidates import CLASSES, frame_conductance
from gridops import solve_screened


def random_field(feat, params):
    ny, nx = feat["ny"], feat["nx"]
    ii = np.arange(nx)[None, :]
    jj = np.arange(ny)[:, None]
    out = {}
    for k, c in enumerate(CLASSES):
        h = np.sin((ii + 1) * (12.9898 + 3.1 * k) + (jj + 1) * (78.233 + 5.7 * k) + 11.3 * k) * 43758.5453
        out[c] = h - np.floor(h)
    return out


def constant_field(feat, params):
    ny, nx = feat["ny"], feat["nx"]
    return {c: np.full((ny, nx), 0.5, dtype=np.float64) for c in CLASSES}


def pure_harmonic(feat, params):
    q = feat["q"]
    nx, ny = feat["nx"], feat["ny"]
    gx, gy = frame_conductance(feat)
    lam = 1.0 / (float(feat["w_chart"]) ** 2)
    mass = float(feat["dx"] * feat["dy"])
    out = {}
    for c in CLASSES:
        if float(np.max(q[c])) < 0.05:
            out[c] = np.zeros((ny, nx), dtype=np.float64)
            continue
        u = solve_screened(q[c], lam, mass, gx, gy, feat["blocked_h"], feat["blocked_v"])
        out[c] = np.clip(u, 0.0, 1.0)
    return out
