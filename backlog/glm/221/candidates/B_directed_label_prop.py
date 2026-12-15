#!/usr/bin/env python3
"""Family B: normalized random-walker/label propagation with directed permeability K."""
from __future__ import annotations

import numpy as np

from candidates import CLASSES, frame_conductance, make_k
from gridops import solve_directed_screened, solve_screened

FLOOR = 0.01  # uniform context floor so conductance stays positive where unary is empty


def _normalize_context(Q):
    k = Q.shape[0]
    return (Q + FLOOR) / (Q.sum(axis=0, keepdims=True) + k * FLOOR)


def run(feat, params):
    q = feat["q"]
    nx, ny = feat["nx"], feat["ny"]
    gx, gy = frame_conductance(feat)
    lam = 1.0 / (params["l_lambda"] ** 2)
    mass = float(feat["dx"] * feat["dy"])
    kind = params.get("K_kind", "sym")
    K = make_k(kind)
    Q = np.stack([q[c] for c in CLASSES], axis=0)
    active = [k for k in range(len(CLASSES)) if float(np.max(Q[k])) > 0.05]
    if kind == "sym":
        # K_sym (all ones) with normalized context reduces to the symmetric screened solve
        out = np.zeros_like(Q)
        for k in active:
            out[k] = np.clip(
                solve_screened(Q[k], lam, mass, gx, gy, feat["blocked_h"], feat["blocked_v"]),
                0.0, 1.0,
            )
        return {c: np.clip(out[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}

    bi = CLASSES.index("bank")
    ci = CLASSES.index("channel")
    if min(float(np.max(Q[bi])), float(np.max(Q[ci]))) < 0.05:
        out = np.zeros_like(Q)
        for k in active:
            out[k] = np.clip(
                solve_screened(Q[k], lam, mass, gx, gy, feat["blocked_h"], feat["blocked_v"]),
                0.0, 1.0,
            )
        return {c: np.clip(out[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}
    n_outer = 3
    eta = 0.7
    m = _normalize_context(np.minimum(Q, 1.0))
    U = np.zeros_like(Q)
    for _ in range(n_outer):
        U_new = np.zeros_like(Q)
        for k in active:
            if k in (bi, ci):
                A = np.tensordot(K[k], m, axes=(0, 0))  # sum_s K[k,s]*m_s
                ch_lr = gx * A[:, 1:]
                ch_rl = gx * A[:, :-1]
                cv_ud = gy * A[1:, :]
                cv_du = gy * A[:-1, :]
                u = solve_directed_screened(Q[k], lam, mass, ch_lr, ch_rl, cv_ud, cv_du,
                                            x0=U[k], tol=1e-5, maxiter=150)
            else:
                u = solve_screened(Q[k], lam, mass, gx, gy, feat["blocked_h"], feat["blocked_v"],
                                   x0=U[k], tol=1e-5, maxiter=250)
            U_new[k] = np.clip(u, 0.0, 1.0)
        U = U_new
        m_new = _normalize_context(U)
        delta = float(np.max(np.abs(m_new - m)))
        m = (1.0 - eta) * m + eta * m_new
        if delta < 1e-3:
            break
    return {c: np.clip(U[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}
