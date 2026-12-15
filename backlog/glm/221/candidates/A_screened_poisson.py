#!/usr/bin/env python3
"""Family A: morphometric unary fields + symmetric barrier-guarded screened Poisson."""
from __future__ import annotations

import numpy as np

from candidates import CLASSES, frame_conductance
from gridops import project_simplex_rows, solve_screened


def run(feat, params):
    q = feat["q"]
    nx, ny = feat["nx"], feat["ny"]
    gx, gy = frame_conductance(feat)
    lam = 1.0 / (params["l_lambda"] ** 2)
    mass = float(feat["dx"] * feat["dy"])
    fields = np.zeros((len(CLASSES), ny, nx), dtype=np.float64)
    for k, c in enumerate(CLASSES):
        if float(np.max(q[c])) < 1e-9:
            continue
        u = solve_screened(q[c], lam, mass, gx, gy, feat["blocked_h"], feat["blocked_v"])
        fields[k] = np.clip(u, 0.0, 1.0)
    if params.get("form") == "simplex":
        fields = project_simplex_rows(fields.reshape(len(CLASSES), ny * nx))
        fields = fields.reshape(len(CLASSES), ny, nx)
    return {c: np.clip(fields[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}
