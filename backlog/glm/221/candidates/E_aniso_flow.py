#!/usr/bin/env python3
"""Family E: structure-tensor CED anisotropic diffusion + channel-aligned flow accumulation and
upwind downstream advection, with directed permeability K on the nested pair."""
from __future__ import annotations

import numpy as np

from candidates import CLASSES, make_k
from features import robust_scale, sigmoid
from gridops import solve_directed_screened, solve_symmetric_cg

FLOOR = 0.01


def _tensor_fields(feat, rho_factor, alpha):
    key = str(rho_factor)
    tensors = feat["tensors"]
    if key not in tensors:
        from features import barrier_blur, structure_tensor

        sigma_cells = max(0.35, rho_factor * float(feat["w_chart"]) / float(feat["dx"]))
        jxx, jxy, jyy = structure_tensor(feat["gx"], feat["gy"], feat["water"], sigma_cells)
    else:
        jxx, jxy, jyy = tensors[key]
    tr = jxx + jyy
    diff = jxx - jyy
    disc = np.sqrt(diff * diff + 4.0 * jxy * jxy)
    l1 = 0.5 * (tr + disc)
    l2 = 0.5 * (tr - disc)
    coh = ((l1 - l2) / (l1 + l2 + 1e-12)) ** 2
    # eigenvector of l1 (gradient direction across contours)
    e1x = np.where(np.abs(jxy) + np.abs(diff) > 1e-18,
                   (l1 - jyy) / np.sqrt((l1 - jyy) ** 2 + jxy ** 2 + 1e-30),
                   np.where(jxx >= jyy, 1.0, 0.0))
    e1x = np.where(np.abs(l1 - jyy) + np.abs(jxy) < 1e-18, 1.0, e1x)
    e1y = np.where(np.abs(jxy) > 1e-18,
                   jxy / (np.sqrt((l1 - jyy) ** 2 + jxy ** 2 + 1e-30) + 1e-30),
                   0.0)
    norm = np.sqrt(e1x * e1x + e1y * e1y)
    e1x = e1x / np.maximum(norm, 1e-12)
    e1y = e1y / np.maximum(norm, 1e-12)
    e2x = -e1y
    e2y = e1x
    d_perp = alpha + (1.0 - alpha) * (1.0 - coh)
    d_par = np.ones_like(d_perp)
    dxx = d_par * e2x * e2x + d_perp * e1x * e1x
    dxy = d_par * e2x * e2y + d_perp * e1x * e1y
    dyy = d_par * e2y * e2y + d_perp * e1y * e1y
    return dxx, dxy, dyy, coh


def _normalize_context(Q):
    k = Q.shape[0]
    return (Q + FLOOR) / (Q.sum(axis=0, keepdims=True) + k * FLOOR)


def _advection_weights(feat, water):
    """Upwind directed increments (downstream cell pulls from upstream) per edge."""
    z = feat["z"]
    dx = float(feat["dx"])
    blocked_h = feat["blocked_h"]
    blocked_v = feat["blocked_v"]
    # depth positive down: flow from shallower (low z) to deeper (high z)
    dzx = z[:, 1:] - z[:, :-1]
    dzy = z[1:, :] - z[:-1, :]
    scale = max(float(feat["relief"]) / max(float(feat["w_chart"]) / dx, 1.0), 1e-6)
    fx = np.maximum(0.0, dzx) / (np.abs(dzx) + 0.1 * scale)  # flow L->R
    fy = np.maximum(0.0, dzy) / (np.abs(dzy) + 0.1 * scale)  # flow U->D
    # downstream R pulls from L: weight at R toward L; downstream L pulls from R for dz<0
    left_pull_right = np.maximum(0.0, -dzx) / (np.abs(dzx) + 0.1 * scale)  # flow R->L
    up_pull_down = np.maximum(0.0, -dzy) / (np.abs(dzy) + 0.1 * scale)
    adv = 0.5
    add_rl = adv * (~blocked_h) * fx          # ch_rl: right node pulls left
    add_lr = adv * (~blocked_h) * left_pull_right
    add_du = adv * (~blocked_v) * fy          # cv_du: lower node pulls upper
    add_ud = adv * (~blocked_v) * up_pull_down
    return add_lr, add_rl, add_ud, add_du


def run(feat, params):
    q = feat["q"]
    nx, ny = feat["nx"], feat["ny"]
    alpha = float(params["alpha"])
    rho_factor = float(params["rho_factor"])
    kind = params.get("K_kind", "sym")
    K = make_k(kind)
    dxx, dxy, dyy, coh = _tensor_fields(feat, rho_factor, alpha)
    blocked_h = feat["blocked_h"]
    blocked_v = feat["blocked_v"]
    open_h = (~blocked_h).astype(np.float64)
    open_v = (~blocked_v).astype(np.float64)
    gx = open_h * 0.5 * (dxx[:, :-1] + dxx[:, 1:])
    gy = open_v * 0.5 * (dyy[:-1, :] + dyy[1:, :])
    mass = float(feat["dx"] * feat["dy"])
    lam = 1.0 / (0.5 * float(feat["w_chart"])) ** 2
    flow = feat["flow_log"]
    fn = flow / robust_scale(flow, feat["water"], 90.0)
    flow_prior = sigmoid((fn - 1.0) / 0.5)
    Q = np.stack([q[c] for c in CLASSES], axis=0)
    p = Q.copy()
    ci = CLASSES.index("channel")
    p[ci] = np.clip(np.maximum(p[ci], 0.6 * flow_prior * (feat["water"] > 0.5)), 0.0, 1.0)
    active = [k for k in range(len(CLASSES)) if float(np.max(p[k])) > 0.20]
    bi = CLASSES.index("bank")

    def solve_cell(k, A, adv_channel, x0=None):
        if A is not None and (k in (bi, ci)):
            Aarr = A[k]
            ch_lr = gx * Aarr[:, 1:]
            ch_rl = gx * Aarr[:, :-1]
            cv_ud = gy * Aarr[1:, :]
            cv_du = gy * Aarr[:-1, :]
            src = p[k]
            if k == ci and adv_channel is not None:
                add_lr, add_rl, add_ud, add_du = adv_channel
                ch_lr = ch_lr + gx * add_lr
                ch_rl = ch_rl + gx * add_rl
                cv_ud = cv_ud + gy * add_ud
                cv_du = cv_du + gy * add_du
            return solve_directed_screened(src, lam, mass, ch_lr, ch_rl, cv_ud, cv_du,
                                           x0=x0, tol=5e-4, maxiter=60)
        # symmetric anisotropic solve (K_sym or uninvolved class): use symmetric operator
        if k == ci and adv_channel is not None:
            add_lr, add_rl, add_ud, add_du = adv_channel
            # asymmetric anisotropic + advection for channel
            ch_lr = gx + gx * add_lr
            ch_rl = gx + gx * add_rl
            cv_ud = gy + gy * add_ud
            cv_du = gy + gy * add_du
            return solve_directed_screened(p[k], lam, mass, ch_lr, ch_rl, cv_ud, cv_du,
                                           x0=x0, tol=5e-4, maxiter=60)
        return solve_symmetric_cg(p[k], lam, mass, gx, gy, x0=x0, tol=5e-4, maxiter=70)

    adv = _advection_weights(feat, feat["water"])
    if kind != "sym" and min(float(np.max(p[bi])), float(np.max(p[ci]))) < 0.05:
        kind = "sym"
    if kind == "sym":
        out_q = np.zeros_like(Q)
        for k in active:
            out_q[k] = np.clip(solve_cell(k, None, adv if k == ci else None), 0.0, 1.0)
        return {c: np.clip(out_q[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}

    m = _normalize_context(np.minimum(Q, 1.0))
    U = np.zeros_like(Q)
    for _ in range(2):
        A = np.zeros_like(Q)
        for r in range(len(CLASSES)):
            A[r] = np.tensordot(K[r], m, axes=(0, 0))
        U_new = np.zeros_like(Q)
        for k in active:
            U_new[k] = np.clip(solve_cell(k, A, adv if k == ci else None, x0=U[k]), 0.0, 1.0)
        U = U_new
        m_new = _normalize_context(U)
        m = 0.4 * m + 0.6 * m_new
    return {c: np.clip(U[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}
