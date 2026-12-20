#!/usr/bin/env python3
"""#237 R1: axis-first channel prototype with source depth/isobath evidence (no DEEP_FRAC).

Derived from the #236 final candidate (S236/candidate_rA/axis_prototype_final.py, sha a44dbe90...).
#237 changes (rule R1, backlog/glm/237/LEDGER.md): the global depth-quantile gate DEEP_FRAC is
removed; each axis section must be source-constrained (chart sounding in the centre box, or the
same source isobath level shallower than the centre crossing both flanks) and its TIN
centre-over-bank margin must exceed max(Z_MARGIN_FRAC * z_rng, ZOC_A + ZOC_B * depth) (CATZOC A2/B
depth accuracy; R1 used A2/B 1.0 m + 2%, R2 uses A1 0.5 m + 1%). Unconstrained sections are 'insufficient' (unknown, no cells); short unconstrained
gaps between supported sections (<= BRIDGE_SND * median sounding spacing) are bridged.
Reads only META/CONTOUR/SOUNDING from scene['chart'].

#236 method description follows.

Contract: detect(feat, scene) -> {'axes': [...], 'cells': bool mask}.

Method (data units only; dx, depth range z_rng = p95(z)-p5(z)):

1. Scale-space depth-ridge response on z_p1.
   For Gaussian scales sigma = k * dx (k in SIGMA_CELLS), smooth z (normalised
   convolution with finite mask), compute the world-coordinate Hessian
   (l1 <= l2 eigenvalues).  A channel is a ridge of depth (z positive down):
   l1 < 0 across the axis, l2 not strongly negative along it (a round basin has
   l2 ~ l1 and is suppressed by the line factor).  Scale-normalised response
     R_s = max(-l1, 0) * clip((-l1 + l2)/(-l1), 0, 1) * (sigma_m^2 / z_rng).
   Best scale per pixel gives R, normal direction (eigenvector of l1) and
   sigma_best.  Ridge pixels are non-maximum-suppressed along the normal at
   one cell and thresholded at R_MIN.

2. Ordered axes from ridge components.
   Each 8-connected ridge component is decomposed into ordered pixel paths by
   iterative graph-diameter extraction.  Paths are resampled at ~DX_FRAC * dx
   along arclength and lightly smoothed; an axis is kept only if its
   supported length is at least MIN_AXIS_LEN_DX * dx and its length exceeds
   MIN_ASPECT * median(width_m) (elongation rejects basins/blobs).

3. Basin gate. Along the longest supported run, split vertices into outer
   quarters and central half; reject an axis if the median centre depth of the
   central half exceeds both outer-quarter medians by more than
   HUMP_FRAC * median relief_m (= 0.50).  A broad basin has such a longitudinal
   depth hump; a channel strip / sloped fairway does not.

4. Width and evidence at every axis sample (normal n = (-ty, tx)).
   Width starts at 2 * sigma_best and is refined by finding, on each side, the
   half-depth crossing between the centre depth (median |s| <= 0.25 w) and the
   flank depth (median 0.75w <= |s| <= 1.5w); width = distance between left
   and right crossings, clipped to [2*dx, 2.5*max_grid_half].  Evidence uses
   the independent open-scorer offsets: center = median z at
   w*[-0.25,-0.125,0,0.125,0.25], left/right = median z at
   -/+ w*[0.75,1,1.25,1.5].  margin_m = center - max(left, right);
   relief_m = center - min(left, right).  Missing group samples -> status
   'insufficient' with None values (never silent success).
   status: 'supported' if margin > Z_MARGIN_FRAC * z_rng,
           'weak'      if 0 < margin <= Z_MARGIN_FRAC * z_rng,
           'absent'    if margin <= 0,
           'insufficient' if any group has no finite depth sample.

4. Cells.  For every axis run of consecutive supported/weak samples, cells are
   grid-cell centres within half the linearly interpolated width of the run
   polyline (distance to the supported segments only).  Absent/insufficient
   samples and gaps emit no cells; cells are derived exclusively from axes.

No chart/rcid/scene literals, no DRGARE/FAIRWY/DEPARE/WALL/LAND input.
"""
from __future__ import annotations

import heapq
import math
from collections import deque

import numpy as np

# ---------------- parameters (data units, see RESULTS.md) ----------------
SIGMA_CELLS = (1.6, 2.4, 3.6, 5.4, 8.1, 12.1)  # Gaussian scales / dx
HP_EXP = 2.0                                   # Hessian scale exponent
R_MIN = 0.030                                  # scale-norm ridge threshold
Z_MARGIN_FRAC = 0.02                           # weak/supported margin / z_rng
MIN_AXIS_LEN_DX = 8.0                          # shortest emitted axis / dx
MIN_ASPECT = 1.2                               # axis length / median width
DX_FRAC = 1.0                                  # axis vertex spacing / dx
PATH_SMOOTH = 3.0                              # tangent smoothing (vertices)
WIDTH_ITERS = 3
WIDTH_STEP_FRAC = 0.5                          # profile sampling step / dx
WIDTH_SEARCH = 2.2                             # width crossing search / w
WIDTH_MAX_GRID = 0.25                          # max width / min(grid extent)
WIDTH_GROW = 1.15                              # max refinement width / scale width
ZOC_A = 0.5                                    # CATZOC A1 depth accuracy, constant (m) [R2]
ZOC_B = 0.01                                   # CATZOC A1 depth accuracy, depth fraction [R2]
BRIDGE_SND = 2.0                               # max unconstrained gap / median sounding spacing
R1_NOSIG = False                               # ablation only; not used in final rule
SND_ALONG = 1.0                                # sounding window / local sounding spacing
SND_CONSIST_RELIEF = 1.0                       # sounding-centre consistency / section relief
SND_WIN = 0.6                                  # sounding window cap / emitted width
BRACKET_W = 1.5                                # isobath bracket search / emitted width
INCLUDE_WEAK = False                           # weak sections emit no cells
PLATEAU_FRAC = 0.5                             # basin plateau rim / supported run length
REQUIRE_SOUNDING = True                        # sounding-chain gate
RECENTER_MAX = 0.75                              # max centre shift / width
CLEAN_AXISLESS = True                          # drop cell comps without axis sample
HUMP_FRAC = 0.50                               # basin longitudinal hump / relief


# ---------------- basic numerical helpers ----------------
def _gauss_kernel(sigma):
    r = max(1, int(math.ceil(3.0 * sigma)))
    x = np.arange(-r, r + 1, dtype=np.float64)
    k = np.exp(-0.5 * (x / sigma) ** 2)
    k /= k.sum()
    return k


def _blur_zero(a, sigma):
    """Separable Gaussian blur with zero outside (caller handles finite mask)."""
    k = _gauss_kernel(sigma)
    r = len(k) // 2
    ny, nx = a.shape
    if ny < 2 or nx < 2:
        return a.copy()
    p = np.pad(a, ((0, 0), (r, r)), mode="constant")
    tmp = np.zeros_like(a, dtype=np.float64)
    for t, w in enumerate(k):
        tmp += w * p[:, t:t + nx]
    p = np.pad(tmp, ((r, r), (0, 0)), mode="constant")
    out = np.zeros_like(a, dtype=np.float64)
    for t, w in enumerate(k):
        out += w * p[t:t + ny, :]
    return out


def _blur_finite(z, sigma):
    fin = np.isfinite(z)
    w = fin.astype(np.float64)
    zf = np.where(fin, z, 0.0)
    num = _blur_zero(zf, sigma)
    den = _blur_zero(w, sigma)
    out = np.full(z.shape, np.nan, dtype=np.float64)
    ok = den > 0.08
    out[ok] = num[ok] / den[ok]
    return out, den


def _bilinear_scalar(a, x, y, x0, y0, dx, fill=np.nan):
    ny, nx = a.shape
    if nx < 2 or ny < 2:
        return np.full(np.shape(x), fill, dtype=np.float64)
    fi = (np.asarray(x, dtype=np.float64) - x0) / dx
    fj = (np.asarray(y, dtype=np.float64) - y0) / dx
    out = np.full(fi.shape, fill, dtype=np.float64)
    ok = (fi >= 0.0) & (fi <= nx - 1) & (fj >= 0.0) & (fj <= ny - 1)
    if not ok.any():
        return out
    fi_ok = fi[ok]
    fj_ok = fj[ok]
    i0 = np.floor(fi_ok).astype(int)
    j0 = np.floor(fj_ok).astype(int)
    i0 = np.clip(i0, 0, nx - 2)
    j0 = np.clip(j0, 0, ny - 2)
    di = fi_ok - i0
    dj = fj_ok - j0
    v = (a[j0, i0] * (1 - di) * (1 - dj) +
         a[j0, i0 + 1] * di * (1 - dj) +
         a[j0 + 1, i0] * (1 - di) * dj +
         a[j0 + 1, i0 + 1] * di * dj)
    out[ok] = v
    return out


def _nearest_idx(x, y, x0, y0, dx, ny, nx):
    ii = np.rint((np.asarray(x) - x0) / dx).astype(int)
    jj = np.rint((np.asarray(y) - y0) / dx).astype(int)
    ok = (ii >= 0) & (ii < nx) & (jj >= 0) & (jj < ny)
    return np.clip(ii, 0, nx - 1), np.clip(jj, 0, ny - 1), ok


# ---------------- scale-space ridge response ----------------
def _ridge_response(z, dx, sigma_cells):
    """Return R, nx_map, ny_map, sigma_map (metres) and z_rng."""
    ny, nx = z.shape
    fin = np.isfinite(z)
    zw = z[fin]
    if zw.size < 16:
        zeros = np.zeros((ny, nx), dtype=np.float64)
        return zeros, zeros, np.ones_like(zeros), np.full((ny, nx), dx), 0.0
    z_rng = float(np.percentile(zw, 95) - np.percentile(zw, 5))
    if not np.isfinite(z_rng) or z_rng <= 1e-9:
        z_rng = max(float(np.nanmax(zw) - np.nanmin(zw)), 1e-9)
    R = np.zeros((ny, nx), dtype=np.float64)
    nxs = np.zeros((ny, nx), dtype=np.float64)
    nys = np.ones((ny, nx), dtype=np.float64)
    smap = np.full((ny, nx), dx, dtype=np.float64)
    valid_any = np.zeros((ny, nx), bool)
    for k in sigma_cells:
        sig_px = float(k)
        sig_m = sig_px * dx
        zs, den = _blur_finite(z, sig_px)
        ok = den > 0.08
        if ok.sum() < 16:
            continue
        gy = np.gradient(zs, dx, axis=0)
        gx = np.gradient(zs, dx, axis=1)
        dxx = np.gradient(gx, dx, axis=1)
        dyy = np.gradient(gy, dx, axis=0)
        dxy = 0.5 * (np.gradient(gy, dx, axis=1) + np.gradient(gx, dx, axis=0))
        bad = ~(np.isfinite(dxx) & np.isfinite(dyy) & np.isfinite(dxy))
        dxx = np.where(bad, 0.0, dxx)
        dyy = np.where(bad, 0.0, dyy)
        dxy = np.where(bad, 0.0, dxy)
        half = 0.5 * (dxx - dyy)
        disc = np.sqrt(half * half + dxy * dxy)
        tr = dxx + dyy
        l1 = 0.5 * tr - disc
        l2 = 0.5 * tr + disc
        a = np.maximum(-l1, 0.0)
        with np.errstate(divide="ignore", invalid="ignore"):
            linefac = np.clip((a + l2) / np.where(a > 1e-12, a, 1.0), 0.0, 1.0)
        linefac = np.where(a > 1e-12, linefac, 0.0)
        Rs = linefac * a * (sig_m ** HP_EXP) / z_rng
        Rs = np.where(ok & np.isfinite(Rs), Rs, 0.0)
        # eigenvector normal (direction of l1)
        theta = 0.5 * np.arctan2(2.0 * dxy, dxx - dyy)
        vnx = -np.sin(theta)
        vny = np.cos(theta)
        better = (Rs > R) & (Rs > 0)
        R = np.where(better, Rs, R)
        nxs = np.where(better, vnx, nxs)
        nys = np.where(better, vny, nys)
        smap = np.where(better, sig_m, smap)
        valid_any |= better
    return R, nxs, nys, smap, z_rng


def _nms_ridge(R, nxs, nys, r_min, dx, x0, y0):
    ny, nx = R.shape
    ys, xs = np.mgrid[0:ny, 0:nx]
    wx = x0 + xs * dx
    wy = y0 + ys * dx
    d = 1.1 * dx
    Rp = _bilinear_scalar(R, wx + nxs * d, wy + nys * d, x0, y0, dx, fill=0.0)
    Rm = _bilinear_scalar(R, wx - nxs * d, wy - nys * d, x0, y0, dx, fill=0.0)
    keep = (R > r_min) & (R >= Rp) & (R >= Rm)
    # collapse exact plateaus deterministically to upper/left pixel handled by
    # strict on one side: require R > Rp or R > Rm
    keep &= (R > Rp) | (R > Rm)
    return keep


# ---------------- graph path extraction ----------------
def _dijkstra_path(pix, start):
    """pix: list of (j,i). Returns (dists dict, prev dict, farthest key)."""
    coord_to_idx = {p: k for k, p in enumerate(pix)}
    dist = np.full(len(pix), np.inf)
    prev = np.full(len(pix), -1, dtype=int)
    dist[start] = 0.0
    heap = [(0.0, start)]
    while heap:
        d, u = heapq.heappop(heap)
        if d > dist[u] + 1e-12:
            continue
        j, i = pix[u]
        for dj in (-1, 0, 1):
            for di in (-1, 0, 1):
                if dj == 0 and di == 0:
                    continue
                v = coord_to_idx.get((j + dj, i + di))
                if v is None:
                    continue
                w = 1.41421356237 if (dj != 0 and di != 0) else 1.0
                nd = d + w
                if nd < dist[v] - 1e-12:
                    dist[v] = nd
                    prev[v] = u
                    heapq.heappush(heap, (nd, v))
    # pick farthest finite
    finite = np.isfinite(dist)
    if not finite.any():
        return dist, prev, start
    idx = np.where(finite)[0]
    far = int(idx[np.argmax(dist[idx])])
    return dist, prev, far


def _extract_paths_from_mask(mask, min_len_px):
    """Decompose every 8-connected ridge component into ordered paths.

    For each component, extract its graph diameter path, remove those pixels,
    and repeat on the remainder so T/Y branches become separate axes.
    """
    ny, nx = mask.shape
    rem = mask.copy()
    paths = []
    # find connected components once
    lab = np.zeros(mask.shape, dtype=np.int32)
    comps = []
    cc = 0
    for j0, i0 in zip(*np.nonzero(rem)):
        if lab[j0, i0]:
            continue
        cc += 1
        stack = [(int(j0), int(i0))]
        lab[j0, i0] = cc
        pixels = []
        while stack:
            j, i = stack.pop()
            pixels.append((int(j), int(i)))
            for dj in (-1, 0, 1):
                for di in (-1, 0, 1):
                    if dj == 0 and di == 0:
                        continue
                    jj = j + dj
                    ii = i + di
                    if (0 <= jj < ny and 0 <= ii < nx and rem[jj, ii]
                            and not lab[jj, ii]):
                        lab[jj, ii] = cc
                        stack.append((jj, ii))
        comps.append(pixels)
    # split each component into diameter paths by repeated dilation on the
    # remaining connected sub-components (a removed path may leave several
    # disconnected arms, including branch arms)
    for pixels in comps:
        if len(pixels) < min_len_px:
            continue
        work = set(pixels)
        while len(work) >= min_len_px:
            # connected sub-components of work
            seen = set()
            subs = []
            for p in work:
                if p in seen:
                    continue
                q = deque([p]); seen.add(p); sub = []
                while q:
                    j, i = q.popleft(); sub.append((j, i))
                    for dj in (-1, 0, 1):
                        for di in (-1, 0, 1):
                            if dj == 0 and di == 0:
                                continue
                            nb = (j + dj, i + di)
                            if nb in work and nb not in seen:
                                seen.add(nb); q.append(nb)
                subs.append(sub)
            best_path = None
            best_sub = None
            for sub in subs:
                if len(sub) < min_len_px:
                    work.difference_update(sub)
                    continue
                order = sorted(range(len(sub)),
                               key=lambda t: (sub[t][0] + sub[t][1]))
                start = order[0]
                _, _, far1 = _dijkstra_path(sub, start)
                dist, prev, far2 = _dijkstra_path(sub, far1)
                pidx = []
                cur = far2
                while cur != -1:
                    pidx.append(cur)
                    if cur == far1:
                        break
                    cur = int(prev[cur])
                pidx = pidx[::-1]
                if len(pidx) < min_len_px:
                    work.difference_update(sub)
                    continue
                if best_path is None or len(pidx) > len(best_path):
                    best_path = [sub[t] for t in pidx]
                    best_sub = sub
            if best_path is None:
                break
            paths.append(best_path)
            work.difference_update(best_path)
    return paths


def _smooth_polyline(pts, sigma):
    """Gaussian smoothing of ordered (N,2) polyline with edge padding."""
    n = len(pts)
    if n < 3 or sigma <= 0:
        return pts
    k = _gauss_kernel(sigma)
    r = len(k) // 2
    out = np.empty_like(pts)
    for c in range(2):
        p = np.pad(pts[:, c], (r, r), mode="edge")
        acc = np.zeros(n)
        for t, w in enumerate(k):
            acc += w * p[t:t + n]
        out[:, c] = acc
    return out


def _resample_polyline(pts, step):
    seg = np.diff(pts, axis=0)
    sl = np.hypot(seg[:, 0], seg[:, 1])
    keep = sl > 1e-9
    if not keep.any():
        return None
    cum = np.concatenate([[0.0], np.cumsum(sl)])
    total = float(cum[-1])
    n = max(2, int(math.ceil(total / step)) + 1)
    ss = np.linspace(0.0, total, n)
    x = np.interp(ss, cum, pts[:, 0])
    y = np.interp(ss, cum, pts[:, 1])
    return np.stack([x, y], 1)


# ---------------- width / evidence ----------------
def _profile_evidence(z, x, y, tx, ty, w, dx, x0, y0):
    nx_, ny_ = -ty, tx
    we = max(float(w), 2.0 * float(dx))
    c_off = we * np.array([-0.25, -0.125, 0.0, 0.125, 0.25])
    f_off = we * np.array([0.75, 1.0, 1.25, 1.5])
    def sample(offsets):
        xs = x + nx_ * offsets
        ys = y + ny_ * offsets
        vals = _bilinear_scalar(z, xs, ys, x0, y0, dx, fill=np.nan)
        vals = vals[np.isfinite(vals)]
        return (float(np.median(vals)) if vals.size else None), int(vals.size)
    zc, nc = sample(c_off)
    zl, nl = sample(-f_off)
    zr, nr = sample(f_off)
    ns = int(nc + nl + nr)
    if zc is None or zl is None or zr is None:
        return None, dict(status="insufficient", margin_m=None, center_z=zc,
                          left_z=zl, right_z=zr, relief_m=None, n_samples=ns)
    margin = zc - max(zl, zr)
    relief = zc - min(zl, zr)
    return margin, dict(status=None, margin_m=float(margin), center_z=float(zc),
                        left_z=float(zl), right_z=float(zr),
                        relief_m=float(relief), n_samples=ns)


def _estimate_width(z, x, y, tx, ty, w0, dx, x0, y0, wmax):
    """Half-depth crossing width along normal, iterated from 2*sigma_best.

    Refinement is bounded to at most WIDTH_GROW * w0 (the scale-space width)
    so a gently sloping outer flank cannot drag the window outward.
    """
    nxp, nyp = -ty, tx
    wcap = float(np.clip(w0 * WIDTH_GROW, 2.0 * dx, wmax))
    w = float(np.clip(w0, 2.0 * dx, wmax))
    step = max(dx * WIDTH_STEP_FRAC, dx * 0.25)
    off = 0.0
    for _ in range(WIDTH_ITERS):
        half = WIDTH_SEARCH * w
        n_s = int(math.ceil(half / step))
        ss = np.arange(-n_s, n_s + 1, dtype=float) * step
        zs = _bilinear_scalar(z, x + nxp * ss, y + nyp * ss, x0, y0, dx, fill=np.nan)
        if not np.isfinite(zs).any():
            break
        # light 3-point median along profile
        if zs.size >= 5:
            zp = zs.copy()
            for k in range(1, zs.size - 1):
                vals = np.array([zs[k - 1], zs[k], zs[k + 1]], float)
                vals = vals[np.isfinite(vals)]
                zp[k] = float(np.median(vals)) if vals.size else np.nan
            zs = zp
        cwin = np.abs(ss) <= 0.25 * w
        lwin = (ss <= -0.75 * w) & (ss >= -1.5 * w)
        rwin = (ss >= 0.75 * w) & (ss <= 1.5 * w)
        zc = np.nanmedian(zs[cwin]) if np.isfinite(zs[cwin]).any() else np.nan
        zl = np.nanmedian(zs[lwin]) if np.isfinite(zs[lwin]).any() else np.nan
        zr = np.nanmedian(zs[rwin]) if np.isfinite(zs[rwin]).any() else np.nan
        if not (np.isfinite(zc) and np.isfinite(zl) and np.isfinite(zr)):
            break
        if not (zl < zc and zr < zc):
            # not both flanks shallower: no geometric width refinement
            break
        lvl_l = 0.5 * (zc + zl)
        lvl_r = 0.5 * (zc + zr)
        # find outermost crossing beyond 0.25*w in each direction
        rl = None
        idx = np.where((ss < -0.25 * w) & np.isfinite(zs))[0]
        # walk from near center outward; take first drop below level
        for k in idx[::-1]:
            if zs[k] <= lvl_l:
                # refine by linear interpolation with previous inward sample
                k2 = k + 1
                if k2 < zs.size and np.isfinite(zs[k2]) and zs[k2] != zs[k]:
                    t = (lvl_l - zs[k]) / (zs[k2] - zs[k])
                    rl = -(ss[k] + t * (ss[k2] - ss[k]))
                else:
                    rl = -ss[k]
                break
        rr = None
        idx = np.where((ss > 0.25 * w) & np.isfinite(zs))[0]
        for k in idx:
            if zs[k] <= lvl_r:
                k2 = k - 1
                if k2 >= 0 and np.isfinite(zs[k2]) and zs[k2] != zs[k]:
                    t = (lvl_r - zs[k]) / (zs[k2] - zs[k])
                    rr = ss[k] + t * (ss[k2] - ss[k])
                else:
                    rr = ss[k]
                break
        if rl is not None and rr is not None:
            w_new = rl + rr
            if np.isfinite(w_new) and w_new > 0:
                w = float(np.clip(w_new, 2.0 * dx, wcap))
                off = float(np.clip(0.5 * (rr - rl), -RECENTER_MAX * wcap,
                                    RECENTER_MAX * wcap))
    return w, off


def _estimate_tangents(pts):
    n = len(pts)
    if n == 1:
        return np.ones(n), np.zeros(n)
    tx = np.gradient(pts[:, 0])
    ty = np.gradient(pts[:, 1])
    nrm = np.hypot(tx, ty)
    bad = nrm < 1e-12
    if bad.all():
        tx = np.ones(n); ty = np.zeros(n); nrm = np.ones(n)
    elif bad.any():
        good = np.where(~bad)[0]
        near = good[np.argmin(np.abs(np.arange(n)[:, None] - good[None, :]), axis=1)]
        tx = np.where(bad, tx[near], tx)
        ty = np.where(bad, ty[near], ty)
        nrm = np.hypot(tx, ty)
    return tx / nrm, ty / nrm


# ---------------- cells ----------------
def _rasterize_run(pts, widths, shape, dx, x0, y0, out):
    """Cells within linearly interpolated width/2 of supported polyline."""
    ny, nx = shape
    for k in range(len(pts) - 1):
        p0 = pts[k]; p1 = pts[k + 1]
        w0 = widths[k]; w1 = widths[k + 1]
        seg = p1 - p0
        L2 = float(seg[0] * seg[0] + seg[1] * seg[1])
        if L2 <= 1e-12:
            continue
        rmax = 0.5 * max(w0, w1)
        xa = min(p0[0], p1[0]) - rmax; xb = max(p0[0], p1[0]) + rmax
        ya = min(p0[1], p1[1]) - rmax; yb = max(p0[1], p1[1]) + rmax
        i0 = max(0, int(math.floor((xa - x0) / dx)))
        i1 = min(nx - 1, int(math.ceil((xb - x0) / dx)))
        j0 = max(0, int(math.floor((ya - y0) / dx)))
        j1 = min(ny - 1, int(math.ceil((yb - y0) / dx)))
        if i1 < i0 or j1 < j0:
            continue
        ii, jj = np.meshgrid(np.arange(i0, i1 + 1), np.arange(j0, j1 + 1))
        px = x0 + ii * dx - p0[0]
        py = y0 + jj * dx - p0[1]
        t_raw = (px * seg[0] + py * seg[1]) / L2
        # Rectangular strip: no end caps, so a supported run never spills
        # across an adjacent absent/insufficient axis section.
        inside = (t_raw >= 0.0) & (t_raw <= 1.0)
        t = np.clip(t_raw, 0.0, 1.0)
        ddx = px - t * seg[0]
        ddy = py - t * seg[1]
        d2 = ddx * ddx + ddy * ddy
        r = 0.5 * (w0 + t * (w1 - w0))
        out[j0:j1 + 1, i0:i1 + 1] |= inside & (d2 <= r * r)


def _resample_axis(points, widths, step):
    """Same arclength resampling convention as axis_eval.resample_axis."""
    pts = np.asarray(points, float)
    w = np.asarray(widths, float)
    if w.ndim == 1 and w.size == 1:
        w = np.full(len(pts), float(w[0]))
    if w.shape != (len(pts),):
        raise ValueError('width_m length != points length')
    seg = np.diff(pts, axis=0)
    sl = np.sqrt((seg ** 2).sum(1))
    if not (sl > 1e-9).any():
        raise ValueError('zero-length axis')
    cum = np.concatenate([[0.0], np.cumsum(sl)])
    total = float(cum[-1])
    if total <= 0:
        raise ValueError('zero-length axis')
    n = max(2, int(math.ceil(total / float(step))) + 1)
    ss = np.linspace(0.0, total, n)
    x = np.interp(ss, cum, pts[:, 0])
    y = np.interp(ss, cum, pts[:, 1])
    ww = np.interp(ss, cum, w)
    return x, y, ww


def _clean_cells(axes, cells, dx, x0, y0):
    """Drop axisless cell components and cells over unsupported axis samples.

    Replicates the scorer's resampled-point status mapping (fractional vertex
    index) and its corridor disk radius (w/2 + 1.5*dx), so a run endpoint can
    never leave cells mapped to an adjacent absent/insufficient vertex.
    """
    ny, nx = cells.shape
    if not cells.any() or not axes:
        return cells
    axis_mask = np.zeros((ny, nx), bool)
    allowed_sup = np.zeros((ny, nx), bool)
    for a in axes:
        try:
            x, y, ww = _resample_axis(a['points'], a['width_m'], dx)
        except Exception:
            continue
        ii = np.rint((x - x0) / dx).astype(int)
        jj = np.rint((y - y0) / dx).astype(int)
        ok = (ii >= 0) & (ii < nx) & (jj >= 0) & (jj < ny)
        axis_mask[jj[ok], ii[ok]] = True
        st = [e['status'] for e in a['evidence']]
        okv = np.array([s in ('supported', 'weak') for s in st], bool)
        if not len(okv):
            continue
        nres = len(x)
        for k in range(nres):
            frac = k / max(1, nres - 1)
            vi = int(round(frac * (len(st) - 1)))
            if vi < 0 or vi >= len(okv) or not okv[vi]:
                continue
            r = 0.5 * float(ww[k]) + 1.5 * dx
            ci = (x[k] - x0) / dx
            cj = (y[k] - y0) / dx
            i0 = max(0, int(math.floor(ci - r / dx)))
            i1 = min(nx - 1, int(math.ceil(ci + r / dx)))
            j0 = max(0, int(math.floor(cj - r / dx)))
            j1 = min(ny - 1, int(math.ceil(cj + r / dx)))
            if i1 < i0 or j1 < j0:
                continue
            gi, gj = np.meshgrid(np.arange(i0, i1 + 1), np.arange(j0, j1 + 1))
            d2 = ((gi * dx + x0 - x[k]) ** 2 + (gj * dx + y0 - y[k]) ** 2)
            allowed_sup[j0:j1 + 1, i0:i1 + 1] |= d2 <= r * r
    cells = cells & allowed_sup
    if not cells.any() or not (axis_mask & cells).any():
        return np.zeros_like(cells)
    lab = np.zeros((ny, nx), np.int32)
    labels = []
    cc = 0
    for j0, i0 in zip(*np.nonzero(cells)):
        if lab[j0, i0]:
            continue
        cc += 1
        stack = [(int(j0), int(i0))]
        lab[j0, i0] = cc
        has_axis = False
        while stack:
            j, i = stack.pop()
            if axis_mask[j, i]:
                has_axis = True
            for dj in (-1, 0, 1):
                for di in (-1, 0, 1):
                    if dj == 0 and di == 0:
                        continue
                    jj = j + dj
                    ii = i + di
                    if (0 <= jj < ny and 0 <= ii < nx and cells[jj, ii]
                            and not lab[jj, ii]):
                        lab[jj, ii] = cc
                        stack.append((jj, ii))
        if not has_axis:
            labels.append(cc)
    out = cells.copy()
    for c in labels:
        out[lab == c] = False
    return out



# ---------------- #237 source evidence (sanitized chart: META/CONTOUR/SOUNDING) ----------------
def _load_sources(path):
    empty = dict(snd=np.zeros((0, 3)), A=np.zeros((0, 2)), B=np.zeros((0, 2)), L=np.zeros(0))
    if not path:
        return empty
    try:
        toks = []
        with open(path) as f:
            for line in f:
                if not line.startswith('#'):
                    toks.extend(line.split())
    except OSError:
        return empty
    sx = sy = 1.0; ox = oy = 0.0
    snd = []; A = []; B = []; L = []
    i = 0
    def isnum(t):
        try:
            float(t); return True
        except (TypeError, ValueError):
            return False
    while i < len(toks):
        kw = toks[i]; i += 1
        if kw == 'META':
            if all(isnum(toks[i + k]) for k in range(4) if i + k < len(toks)) and i + 3 < len(toks):
                sx, sy, ox, oy = (float(toks[i + k]) for k in range(4)); i += 4
            else:
                sx = sy = float(toks[i]); ox, oy = float(toks[i + 1]), float(toks[i + 2]); i += 3
        elif kw == 'CONTOUR':
            lev = float(toks[i]); n = int(toks[i + 1]); i += 2
            for _ in range(n):
                ax, ay, bx, by = (int(toks[i + k]) for k in range(4)); i += 4
                A.append((ox + ax / sx, oy + ay / sy)); B.append((ox + bx / sx, oy + by / sy)); L.append(lev)
        elif kw == 'SOUNDING':
            n = int(toks[i]); i += 1
            for _ in range(n):
                gx, gy = int(toks[i]), int(toks[i + 1]); d = float(toks[i + 2]); i += 3
                snd.append((ox + gx / sx, oy + gy / sy, d))
        else:
            # any other record type is not part of the depth/isobath interface: stop reading
            break
    return dict(snd=np.array(snd, float).reshape(-1, 3), A=np.array(A, float).reshape(-1, 2),
                B=np.array(B, float).reshape(-1, 2), L=np.array(L, float))


def _median_nn(pts):
    n = len(pts)
    if n < 2:
        return float('inf')
    d = np.empty(n)
    for s in range(0, n, 512):
        q = pts[s:s + 512]
        d2 = ((q[:, None, :] - pts[None, :, :]) ** 2).sum(2)
        d2[np.arange(len(q)), np.arange(s, s + len(q))] = np.inf
        d[s:s + len(q)] = np.sqrt(d2.min(1))
    return float(np.median(d))


def _section_source(src, p, t, w, cz, left_z, right_z, relief, dx, m_snd):
    """Return (constrained, n_centre_soundings, bracket_level or None)."""
    nv = np.array([-t[1], t[0]])
    hs = BRACKET_W * w
    a = max(0.5 * w, 2.0 * dx)
    ncen = 0
    snd = src['snd']
    if len(snd):
        q = snd[:, :2] - p
        ss = q @ nv; uu = q @ t
        win = min(max(0.5 * w, SND_ALONG * m_snd), SND_WIN * w)
        lat = win
        along = win
        inwin = (np.abs(ss) <= lat) & (np.abs(uu) <= along)
        if inwin.any() and cz is not None:
            zs = snd[inwin, 2]
            tol = max(ZOC_A + ZOC_B * max(cz, 0.0),
                      SND_CONSIST_RELIEF * max(relief if relief is not None else 0.0, 0.0))
            ncen = int((zs >= cz - tol).sum())
    lev = None
    A, B, L = src['A'], src['B'], src['L']
    if len(A) and cz is not None:
        q0 = p - hs * nv; q1 = p + hs * nv
        lo = np.minimum(q0, q1); hi = np.maximum(q0, q1)
        m = ((src['xmin'] <= hi[0]) & (src['xmax'] >= lo[0]) &
             (src['ymin'] <= hi[1]) & (src['ymax'] >= lo[1]) & (L < cz))
        if m.any():
            a_ = A[m]; v = B[m] - a_; lv = L[m]
            den = nv[0] * v[:, 1] - nv[1] * v[:, 0]
            wv = a_ - p
            with np.errstate(divide='ignore', invalid='ignore'):
                s = (wv[:, 0] * v[:, 1] - wv[:, 1] * v[:, 0]) / den
                u = (wv[:, 0] * nv[1] - wv[:, 1] * nv[0]) / den
            ok = (np.abs(den) > 1e-12) & (u >= 0) & (u <= 1) & (np.abs(s) <= hs)
            left = set(lv[ok & (s < 0)].tolist()); right = set(lv[ok & (s > 0)].tolist())
            both = left & right
            if both:
                lev = float(max(both))
    return (ncen > 0 or lev is not None), ncen, lev

# ---------------- main entry ----------------
def detect(feat, scene):
    z = np.asarray(feat["z_p1"], dtype=np.float64)
    ny, nx = z.shape
    dx = float(scene["dx"])
    x0 = float(scene.get("x0", 0.0))
    y0 = float(scene.get("y0", 0.0))
    wmax = WIDTH_MAX_GRID * min(ny, nx) * dx
    empty = dict(axes=[], cells=np.zeros((ny, nx), dtype=bool))
    if nx < 3 or ny < 3:
        return empty
    R, nxs, nys, smap, z_rng = _ridge_response(z, dx, SIGMA_CELLS)
    if not np.isfinite(z_rng) or z_rng <= 0 or R.max() <= R_MIN:
        return empty
    ridge = _nms_ridge(R, nxs, nys, R_MIN, dx, x0, y0)
    if not ridge.any():
        return empty
    min_len_px = max(4, int(round(MIN_AXIS_LEN_DX * 0.5)))
    paths = _extract_paths_from_mask(ridge, min_len_px)
    if not paths:
        return empty
    tol_z = Z_MARGIN_FRAC * z_rng
    src = _load_sources(scene.get('chart', ''))
    if len(src['A']):
        src['xmin'] = np.minimum(src['A'][:, 0], src['B'][:, 0]); src['xmax'] = np.maximum(src['A'][:, 0], src['B'][:, 0])
        src['ymin'] = np.minimum(src['A'][:, 1], src['B'][:, 1]); src['ymax'] = np.maximum(src['A'][:, 1], src['B'][:, 1])
    s_snd = _median_nn(src['snd'][:, :2]) if len(src['snd']) else float('inf')
    if not np.isfinite(s_snd):
        s_snd = 0.0
    bridge_len = BRIDGE_SND * s_snd if s_snd > 0 else 0.0
    axes_out = []
    cells = np.zeros((ny, nx), dtype=bool)
    for path in paths:
        arr = np.array([(x0 + i * dx, y0 + j * dx) for (j, i) in path], dtype=float)
        if len(arr) < 2:
            continue
        raw_len = float(np.sum(np.hypot(np.diff(arr[:, 0]), np.diff(arr[:, 1]))))
        if raw_len < MIN_AXIS_LEN_DX * dx:
            continue
        rs = _resample_polyline(arr, DX_FRAC * dx)
        if rs is None or len(rs) < 2:
            continue
        # drop near-duplicate end points
        keep = np.ones(len(rs), bool)
        keep[1:] = np.hypot(np.diff(rs[:, 0]), np.diff(rs[:, 1])) > 1e-6
        rs = rs[keep]
        if len(rs) < 2:
            continue
        rs = _smooth_polyline(rs, PATH_SMOOTH)
        tx, ty = _estimate_tangents(rs)
        # initial widths from sigma_best at nearest pixel
        ii, jj, ok = _nearest_idx(rs[:, 0], rs[:, 1], x0, y0, dx, ny, nx)
        sig0 = np.where(ok, smap[jj, ii], 2.0 * dx)
        widths = np.empty(len(rs), dtype=float)
        shifted = rs.copy()
        for k in range(len(rs)):
            w, off = _estimate_width(z, rs[k, 0], rs[k, 1], tx[k], ty[k],
                                     2.0 * float(sig0[k]), dx, x0, y0, wmax)
            widths[k] = w
            # recenter to the midpoint of the left/right bank crossings
            shifted[k, 0] = rs[k, 0] + (-ty[k]) * off
            shifted[k, 1] = rs[k, 1] + (tx[k]) * off
        rs = _smooth_polyline(shifted, PATH_SMOOTH)
        tx, ty = _estimate_tangents(rs)
        evid = []
        for k in range(len(rs)):
            w = widths[k]
            margin, ev = _profile_evidence(z, rs[k, 0], rs[k, 1],
                                           tx[k], ty[k], w, dx, x0, y0)
            cz = ev["center_z"]
            if R1_NOSIG:
                T = tol_z
            else:
                T = max(tol_z, ZOC_A + ZOC_B * max(cz, 0.0)) if cz is not None else tol_z
            if margin is None:
                con, ncen, lev = False, 0, None
            else:
                con, ncen, lev = _section_source(
                    src, rs[k], np.array([tx[k], ty[k]]), w, cz,
                    ev["left_z"], ev["right_z"], ev["relief_m"], dx, s_snd)
            ev.update(threshold_m=float(T), n_centre_soundings=int(ncen), bracket_level=lev,
                      source=('sounding' if ncen > 0 else ('bracket' if lev is not None else 'none')))
            if margin is None:
                ev["status"] = "insufficient"
            elif margin <= 0.0:
                ev["status"] = "absent"
            elif not con:
                ev["status"] = "insufficient"      # unconstrained by chart sources: unknown
                ev["unconstrained"] = bool(margin > T)
            elif margin > T:
                ev["status"] = "supported"
            else:
                ev["status"] = "weak"
            evid.append(ev)
        # bridging: short unconstrained runs with significant margin between supported sections
        seg_all = np.hypot(np.diff(rs[:, 0]), np.diff(rs[:, 1]))
        kq = 0
        nn_ = len(evid)
        while kq < nn_:
            if not evid[kq].get("unconstrained"):
                kq += 1
                continue
            q0 = kq
            while kq + 1 < nn_ and evid[kq + 1].get("unconstrained"):
                kq += 1
            q1 = kq
            kq += 1
            if q0 == 0 or q1 == nn_ - 1:
                continue
            if evid[q0 - 1]["status"] != "supported" or evid[q1 + 1]["status"] != "supported":
                continue
            glen = float(seg_all[q0 - 1:q1 + 1].sum())
            if glen <= bridge_len:
                for q in range(q0, q1 + 1):
                    evid[q]["status"] = "supported"
                    evid[q]["source"] = "bridged"
        st = [e["status"] for e in evid]
        if R1_NOSIG or INCLUDE_WEAK:
            sup = np.array([s in ("supported", "weak") for s in st], bool)
        else:
            sup = np.array([s == "supported" for s in st], bool)
        if not sup.any():
            continue
        seglen = np.hypot(np.diff(rs[:, 0]), np.diff(rs[:, 1]))
        # basin/closed-depression gate: along the longest supported run, a
        # basin has a longitudinal depth hump (middle deeper than both ends);
        # a channel axis does not.  Reject if hump > HUMP_FRAC * median relief.
        # Also reject a plateau-rim ridge: a flat-bottomed closed pit produces
        # a supported run at the narrow tip of its flat bottom that continues
        # into a one-sided plateau (one flank at the same depth as the centre)
        # while the centre depth stays constant; a channel terminates instead.
        runs = []
        kk = 0
        nn = len(sup)
        while kk < nn:
            if not sup[kk]:
                kk += 1
                continue
            r0 = kk
            while kk + 1 < nn and sup[kk + 1]:
                kk += 1
            runs.append((r0, kk))
            kk += 1
        if runs:
            ra, rb = max(runs, key=lambda ab: ab[1] - ab[0])
            nrun = rb - ra + 1
            rel = [evid[k]["relief_m"] for k in range(ra, rb + 1)
                   if evid[k]["relief_m"] is not None]
            rel_med = abs(float(np.median(rel))) if rel else 0.0
            zrun_all = [evid[k]["center_z"] for k in range(ra, rb + 1)
                        if evid[k]["center_z"] is not None]
            z_med = float(np.median(zrun_all)) if zrun_all else None
            if nrun >= 4:
                aa = max(1, nrun // 4)
                bb = min(nrun - 1, max(aa + 1, nrun - aa))
                zrun = [evid[k]["center_z"] for k in range(ra, rb + 1)]
                if bb > aa and all(v is not None for v in zrun):
                    za = np.median(zrun[:aa])
                    zm = np.median(zrun[aa:bb])
                    zb = np.median(zrun[nrun - aa:])
                    if rel_med > 1e-9:
                        hump = float(zm - max(za, zb))
                        if hump > HUMP_FRAC * rel_med:
                            continue
            if PLATEAU_FRAC < 10.0 and z_med is not None and nrun >= 2:
                run_len = float(np.sum(seglen[ra:rb]))
                tol_pl = max(0.05 * rel_med, 1e-9)
                pl_left = 0.0
                j = ra - 1
                while j >= 0:
                    e = evid[j]
                    if (e["center_z"] is None or e["left_z"] is None or e["right_z"] is None
                            or e["margin_m"] is None):
                        break
                    cz = e["center_z"]; mx = max(e["left_z"], e["right_z"])
                    if (cz >= 0.85 * z_med and e["margin_m"] <= 0.0
                            and abs(mx - cz) <= tol_pl):
                        pl_left += float(seglen[j])
                        j -= 1
                    else:
                        break
                pl_right = 0.0
                j = rb + 1
                while j < nn:
                    e = evid[j]
                    if (e["center_z"] is None or e["left_z"] is None or e["right_z"] is None
                            or e["margin_m"] is None):
                        break
                    cz = e["center_z"]; mx = max(e["left_z"], e["right_z"])
                    if (cz >= 0.85 * z_med and e["margin_m"] <= 0.0
                            and abs(mx - cz) <= tol_pl):
                        pl_right += float(seglen[j - 1])
                        j += 1
                    else:
                        break
                if max(pl_left, pl_right) >= PLATEAU_FRAC * run_len and run_len > 0:
                    continue
        # sounding-chain gate: an emitted axis must contain at least one
        # supported section directly confirmed by a chart sounding whose depth
        # agrees with the TIN centre.  Purely isobath/contour-interpolated
        # ridges inside a closed basin (e.g. a flat-bottomed pit) are rejected.
        if REQUIRE_SOUNDING:
            if not any(st[k] in ("supported",) and evid[k].get("source") == "sounding"
                       for k in range(len(evid))):
                continue
        # axis length along supported samples
        sup_len = float(np.sum(seglen[sup[:-1] & sup[1:]]))
        if sup_len < MIN_AXIS_LEN_DX * dx:
            continue
        med_w = float(np.median(widths[sup]))
        if sup_len < MIN_ASPECT * max(med_w, dx):
            continue
        # sanity: verify widths finite positive
        widths = np.where(np.isfinite(widths) & (widths > 0), widths, 2.0 * dx)
        axis = dict(points=rs.tolist(), width_m=[float(v) for v in widths],
                    evidence=evid)
        axes_out.append(axis)
        # rasterize supported runs only
        k = 0
        n = len(rs)
        while k < n:
            if not sup[k]:
                k += 1
                continue
            k0 = k
            while k + 1 < n and sup[k + 1]:
                k += 1
            k1 = k
            if k1 > k0:
                _rasterize_run(rs[k0:k1 + 1], widths[k0:k1 + 1], (ny, nx),
                               dx, x0, y0, cells)
            k += 1
    if CLEAN_AXISLESS:
        cells = _clean_cells(axes_out, cells, dx, x0, y0)
    return dict(axes=axes_out, cells=cells)
