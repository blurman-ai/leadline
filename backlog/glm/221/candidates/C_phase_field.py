#!/usr/bin/env python3
"""Family C: convex primal-dual (Chambolle-Pock) simplex field with one-sided asymmetric TV
weights from K and a double-well/interface term; interface width tied to eps ~ h_med."""
from __future__ import annotations

import numpy as np

from candidates import CLASSES, make_k
from gridops import project_simplex_rows
from features import barrier_blur, robust_scale, sigmoid


def _u_scale(feat):
    q = feat["q"]
    water = feat["water"] > 0.5
    vals = np.concatenate([q[c][water] for c in CLASSES])
    if vals.size == 0:
        return 0.25
    s = float(np.percentile(vals, 75) - np.percentile(vals, 25))
    return max(s, 0.1)


def _context(feat, active, fields, K):
    k = len(active)
    m = np.maximum(fields, 0.0)
    m = (m + 0.01) / (m.sum(axis=0, keepdims=True) + 0.01 * k)
    A = np.zeros_like(m)
    for r in range(k):
        row = K[active[r]]
        A[r] = np.tensordot(row[active], m, axes=(0, 0))
    return A


def _cp_solve(p, A, lam_data, tv_coeff, dw_coeff, nx, ny, open_h, open_v, n_iters=60):
    k = p.shape[0]
    phi = np.clip(p.copy(), 0.0, 1.0)
    phi = project_simplex_rows(phi.reshape(k, ny * nx)).reshape(k, ny, nx)
    phibar = phi.copy()
    zx = np.zeros((k, ny, nx - 1), dtype=np.float64)
    zy = np.zeros((k, ny - 1, nx), dtype=np.float64)
    tau = 0.3
    sigma = 0.3
    for _ in range(n_iters):
        # dual update for one-sided TV: z in [ -w*a_RL, +w*a_LR ]
        dxv = phibar[:, :, :-1] - phibar[:, :, 1:]
        ax_lr = tv_coeff * A[:, :, 1:] * open_h
        ax_rl = tv_coeff * A[:, :, :-1] * open_h
        zx = np.clip(zx + sigma * dxv, -ax_rl, ax_lr)
        dyv = phibar[:, :-1, :] - phibar[:, 1:, :]
        ay_ud = tv_coeff * A[:, 1:, :] * open_v
        ay_du = tv_coeff * A[:, :-1, :] * open_v
        zy = np.clip(zy + sigma * dyv, -ay_du, ay_ud)
        div = np.zeros_like(phi)
        div[:, :, :-1] += zx
        div[:, :, 1:] -= zx
        div[:, :-1, :] += zy
        div[:, 1:, :] -= zy
        data_grad = lam_data * (phi - p)
        dw_grad = dw_coeff * 2.0 * phi * (1.0 - phi) * (1.0 - 2.0 * phi)
        phi_new = phi - tau * (data_grad + dw_grad + div)
        phi_new = project_simplex_rows(phi_new.reshape(k, ny * nx)).reshape(k, ny, nx)
        phibar = 2.0 * phi_new - phi
        phi = phi_new
    return phi


def run(feat, params):
    q = feat["q"]
    nx, ny = feat["nx"], feat["ny"]
    h_med = float(params.get("h_med", feat["h_med"]))
    eps = float(params["eps_factor"]) * h_med
    lam_d = float(params["lambda_d"]) * _u_scale(feat)
    kind = params.get("K_kind", "sym")
    K = make_k(kind)
    active = [k for k, c in enumerate(CLASSES) if float(np.max(q[c])) > 0.20]
    if not active:
        active = [int(np.argmax([float(np.max(q[c])) for c in CLASSES]))]
    names = [CLASSES[k] for k in active]
    p = np.stack([q[c] for c in names], axis=0)
    A = np.ones_like(p)
    if kind != "sym":
        A = _context(feat, active, p, K)
    tv_coeff = 0.5 * (eps / h_med) ** 2
    dw_coeff = 0.05 * _u_scale(feat) / max(eps / h_med, 0.1)
    open_h = (~feat["blocked_h"]).astype(np.float64)
    open_v = (~feat["blocked_v"]).astype(np.float64)
    phi = _cp_solve(p, A, lam_d, tv_coeff, dw_coeff, nx, ny, open_h, open_v)
    if kind != "sym":
        for _ in range(2):
            A = _context(feat, active, phi, K)
            phi = _cp_solve(p, A, lam_d, tv_coeff, dw_coeff, nx, ny, open_h, open_v, n_iters=36)
    out = {c: np.zeros((ny, nx), dtype=np.float64) for c in CLASSES}
    for r, c in enumerate(names):
        out[c] = np.clip(phi[r], 0.0, 1.0)
    return out
