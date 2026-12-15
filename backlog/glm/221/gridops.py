#!/usr/bin/env python3
"""Deterministic grid operators for #221 candidate families (numpy only, no scipy)."""
from __future__ import annotations

import math

import numpy as np

_DCT_CACHE = {}


def dct_matrix(n):
    key = ("dct", n)
    if key not in _DCT_CACHE:
        i = np.arange(n, dtype=np.float64)[:, None]
        k = np.arange(n, dtype=np.float64)[None, :]
        c = np.cos(math.pi * k * (i + 0.5) / n)
        c *= math.sqrt(2.0 / n)
        c[:, 0] *= math.sqrt(0.5)
        _DCT_CACHE[key] = c
    return _DCT_CACHE[key]


def dct2(a):
    ny, nx = a.shape
    cy = dct_matrix(ny)
    cx = dct_matrix(nx)
    return cy.T @ a @ cx


def idct2(a):
    ny, nx = a.shape
    cy = dct_matrix(ny)
    cx = dct_matrix(nx)
    return cy @ a @ cx.T


def uniform_conductance(nx, ny):
    gx = np.ones((ny, nx - 1), dtype=np.float64)
    gy = np.ones((ny - 1, nx), dtype=np.float64)
    return gx, gy


def barrier_conductance(blocked_h, blocked_v, nx, ny):
    gx = (~blocked_h).astype(np.float64)
    gy = (~blocked_v).astype(np.float64)
    return gx, gy


def apply_directed_L(U, ch_lr, ch_rl, cv_ud, cv_du):
    out = np.zeros_like(U)
    out[:, :-1] += ch_lr * (U[:, :-1] - U[:, 1:])
    out[:, 1:] += ch_rl * (U[:, 1:] - U[:, :-1])
    out[:-1, :] += cv_ud * (U[:-1, :] - U[1:, :])
    out[1:, :] += cv_du * (U[1:, :] - U[:-1, :])
    return out


def diag_outgoing(ch_lr, ch_rl, cv_ud, cv_du):
    ny = ch_lr.shape[0]
    nx = ch_lr.shape[1] + 1
    d = np.zeros((ny, nx), dtype=np.float64)
    d[:, :-1] += ch_lr
    d[:, 1:] += ch_rl
    d[:-1, :] += cv_ud
    d[1:, :] += cv_du
    return d


def solve_uniform_screened(q, lam, mass, nx, ny):
    """Solve (L + lam*M) u = lam*M*q exactly for uniform edge conductance 1 via DCT-II."""
    ax = 2.0 - 2.0 * np.cos(math.pi * np.arange(nx) / nx)
    ay = 2.0 - 2.0 * np.cos(math.pi * np.arange(ny) / ny)
    denom = ay[:, None] + ax[None, :] + lam * mass
    qh = dct2(q)
    uh = lam * mass * qh / denom
    return idct2(uh)


def solve_directed_screened(q, lam, mass, ch_lr, ch_rl, cv_ud, cv_du,
                            x0=None, tol=1e-8, maxiter=400):
    """Solve (L_dir + lam*M) u = lam*M*q by Jacobi-preconditioned BiCGSTAB (matrix-free)."""
    ny = q.shape[0]
    nx = q.shape[1]
    M = float(mass)
    diag = lam * M + diag_outgoing(ch_lr, ch_rl, cv_ud, cv_du)
    invdiag = 1.0 / np.maximum(diag, 1e-12)
    b = (lam * M * q).ravel()

    def matvec(v):
        U = v.reshape(ny, nx)
        out = lam * M * U + apply_directed_L(U, ch_lr, ch_rl, cv_ud, cv_du)
        return out.ravel()

    def precond(v):
        return v * invdiag.ravel()

    x = np.zeros(ny * nx) if x0 is None else x0.ravel().copy()
    r = b - matvec(x)
    if np.linalg.norm(r) <= tol * max(np.linalg.norm(b), 1.0):
        return x.reshape(ny, nx)
    rhat = r.copy()
    rho = 1.0
    alpha = 1.0
    omega = 1.0
    v = np.zeros_like(b)
    p = np.zeros_like(b)
    for _ in range(maxiter):
        rho_new = float(np.dot(rhat, r))
        if abs(rho_new) < 1e-30:
            break
        beta = (rho_new / rho) * (alpha / max(omega, 1e-30))
        p = r + beta * (p - omega * v)
        y = precond(p)
        v = matvec(y)
        denom = float(np.dot(rhat, v))
        if abs(denom) < 1e-30:
            break
        alpha = rho_new / denom
        s = r - alpha * v
        if np.linalg.norm(s) <= tol * max(np.linalg.norm(b), 1.0):
            x = x + alpha * y
            break
        z = precond(s)
        t = matvec(z)
        tt = float(np.dot(t, t))
        omega = float(np.dot(t, s)) / tt if tt > 1e-30 else 0.0
        x = x + alpha * y + omega * z
        r = s - omega * t
        if np.linalg.norm(r) <= tol * max(np.linalg.norm(b), 1.0):
            break
        rho = rho_new
    return x.reshape(ny, nx)


def solve_symmetric_cg(q, lam, mass, gx, gy, x0=None, tol=1e-6, maxiter=300):
    """Jacobi-preconditioned CG for symmetric variable-conductance screened solve."""
    ny, nx = q.shape
    M = float(mass)
    diag = lam * M + diag_outgoing(gx, gx, gy, gy)
    invdiag = 1.0 / np.maximum(diag, 1e-12)
    b = (lam * M * q).ravel()

    def matvec(v):
        U = v.reshape(ny, nx)
        return (lam * M * U + apply_symmetric_L(U, gx, gy)).ravel()

    x = np.zeros(ny * nx) if x0 is None else x0.ravel().copy()
    r = b - matvec(x)
    bn = max(np.linalg.norm(b), 1.0)
    if np.linalg.norm(r) <= tol * bn:
        return x.reshape(ny, nx)
    z = r * invdiag.ravel()
    p = z.copy()
    rz = float(np.dot(r, z))
    for _ in range(maxiter):
        Ap = matvec(p)
        denom = float(np.dot(p, Ap))
        if denom <= 1e-30:
            break
        alpha = rz / denom
        x = x + alpha * p
        r = r - alpha * Ap
        if np.linalg.norm(r) <= tol * bn:
            break
        z = r * invdiag.ravel()
        rz_new = float(np.dot(r, z))
        beta = rz_new / max(rz, 1e-30)
        p = z + beta * p
        rz = rz_new
    return x.reshape(ny, nx)


def solve_screened(q, lam, mass, gx, gy, blocked_h, blocked_v, x0=None, tol=1e-8, maxiter=400):
    """Symmetric screened solve with uniform fast path (DCT) when conductances are uniform."""
    ny, nx = q.shape
    is_uniform = (not np.any(blocked_h)) and (not np.any(blocked_v)) and \
        np.allclose(gx, 1.0) and np.allclose(gy, 1.0)
    if is_uniform:
        return solve_uniform_screened(q, lam, mass, nx, ny)
    return solve_symmetric_cg(q, lam, mass, gx, gy, x0=x0, tol=tol, maxiter=maxiter)


def apply_symmetric_L(U, gx, gy):
    return apply_directed_L(U, gx, gx, gy, gy)


def project_simplex_rows(V):
    """Euclidean projection of each column (vertex) onto the probability simplex; V shape (K,N)."""
    n, k = V.shape[1], V.shape[0]
    U = np.sort(V, axis=0)[::-1, :]
    cssv = np.cumsum(U, axis=0) - 1.0
    ind = np.arange(1, k + 1, dtype=np.float64)[:, None]
    cond = U - cssv / ind > 0.0
    rho = np.sum(cond, axis=0) - 1
    theta = cssv[rho, np.arange(n)] / (rho + 1.0)
    return np.maximum(V - theta[None, :], 0.0)


def project_box(a, lo=0.0, hi=1.0):
    return np.clip(a, lo, hi)
