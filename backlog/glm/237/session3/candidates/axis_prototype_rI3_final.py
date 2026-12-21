#!/usr/bin/env python3
"""#237 rC: axis-first channel prototype from TIN depths and chart soundings/isobaths.

No global chart-depth quantile/percentile gate.  Reads META/CONTOUR/SOUNDING from
scene['chart'] and the TIN depth z_p1; no DRGARE/FAIRWY/DEPARE/WALL/LAND inputs.

Method (data units: dx, emitted width w, local sounding spacing s_snd, depth range
z_rng = p95(z)-p5(z), CATZOC A1 vertical uncertainty 0.5 m + 1% depth):
1. Scale-space depth-ridge response on z_p1 (Hessian l1 across, l2 along; line
   factor suppresses round blobs), NMS, graph-diameter paths, resampled at dx,
   width refined on a transverse profile with recentring.
2. Per-section evidence: TIN centre/flank median depths give margin_m and relief_m;
   significance T = max(0.02*z_rng, 0.5 m + 0.01*depth).  A section is
   source-constrained by a consistent chart sounding in a width/spacing window
   (depth at least the shallower bank within CATZOC A1 + relief) OR by an isobath
   bracket (one source contour level below centre crossing both flanks within
   1.5w).  supported = constrained and margin>T; weak = constrained and
   0<margin<=T (no cells); absent = margin<=0; insufficient = missing TIN depth or
   unconstrained (unknown, no cells).  Short unconstrained gaps <= 2*s_snd between
   supported sections are bridged.
3. Class-based axis gates:
   - longitudinal hump gate (closed basin depth maximum) and plateau-rim gate
     (flat-bottom closed depression whose flat floor continues one side);
   - centre-depth continuity gate: a pit chain returns to bank level in an
     interior measured gap between trough lobes (a non-trough section margin<=0
     or a cross-section within significance T on both sides) by >= 0.5 * local
     relief; weak but still significant troughs are continuous channel;
   - compact closed-isobath gate: a closed pit/basin is bracketed by compact
     closed contour loops (isoperimetric quotient P^2/A below 28; circle 4*pi);
   - enclosed-hollow planform gate: when every bracketing contour loop is closed,
     measure each loop's own planform width at 10% from both ends along its
     principal axis; a lens/spindle depression has every loop tapering below 0.75
     of central width and is rejected, while a channel loop is stadium-like
     (parallel banks) and keeps its width;
     open/branching contours are not rejected.  No sounding is required when an
     isobath bracket constrains the channel.
4. Data-gap bridging: aligned supported/weak axis fragments separated by missing
   TIN depth (<= 4 median widths) are joined into one axis and evidence is
   re-evaluated along the bridge (missing-depth sections stay insufficient).
5. Cells: rectangular strips only around supported axis runs; dropped if axisless,
   outside the supported corridor, or on a cell with non-finite z_p1.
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
COMPACT_RATIO = 28.0                            # closed isobath loop P^2/A below this = compact closed depression (circle 4*pi)
LENS_END_FRAC = 0.10                            # contour-planform width sample position from loop end (fraction of loop length)
LENS_SHAPE_MIN = 0.75                           # enclosed hollow rejected if every bracketing closed contour loop has end/centre width < this (lens/spindle planform)
BRIDGE_GAP_W = 4.0                              # max axis-fragment gap bridged over missing depth / width
BRIDGE_GAP_COS = 0.8                            # min tangent alignment cosine for gap bridging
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
CLOSED_PIT_ASPECT_MAX = 14.0                   # closed flat-bottom depression aspect (length/width) limit; class negatives aspect 1-10, channel length>=6*width
CLOSED_END_REACH_W = 4.0                       # TIN end-closure probe reach beyond axis end / width
CLOSED_END_STEP_W = 0.25                       # TIN end-closure probe step / width
GAP_SIG_FRAC = 1.0                             # bank-return bound / significance T (CATZOC A1: 0.5 m + 1% depth)
CLOSED_COMP_SMALL_N = 16                       # closed contour edges below this = no resolved closed isobath loop (rH)
SND_ANOM_FRAC = 0.25                           # max anomalous-sounding fraction for sounding-only generator (rH)
CLUSTER_SND_FRAC = 0.5                         # anomalous sounding cluster spacing / median sounding NN (rH)
OPEN_EXT_REACH_W = 4.0                         # open-end geometry extension reach / emitted width (rH)
OPEN_EXT_TURN = 0.3                            # tangent turn blend per dx step for open-end extension (rH)
SND_RIDGE_SIGMA = 1.0                          # residual smoothing before bed-ridge recentring / dx (rI)
SND_RECENTER_ITERS = 3                         # bed-relative recentring passes (rI)
W_BED_WIDTH_FRAC = 0.80                        # bed anomaly width level / local peak anomaly relative to trend (rI)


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


def _axis_end_closed(z, p, q, w, dx, x0, y0, tol_z):
    """True iff TIN depth beyond an axis end returns to bank level within
    significance before leaving the scene or encountering missing depth.

    Probe along the outward tangent (p - q) for CLOSED_END_REACH_W widths in
    CLOSED_END_STEP_W-width steps.  The end is open if the probe leaves the
    grid, meets non-finite depth (unknown, never assumed closed), or keeps
    margin > T for the full reach (the trough continues into deeper/equal
    water).  A local loss of margin is a closed wall only when the centre
    depth has also risen to the bank level of the supported end (within T):
    at an end open into equal-depth water the banks deepen to the floor
    rather than the centre rising to the banks (class definition: open at
    least at one end, connecting to deeper or equal water).  Both conditions
    use T = max(0.02*z_rng, 0.5 m + 1% depth), the S-57 CATZOC A1 vertical
    uncertainty floor.
    """
    ny, nx = z.shape
    dx_ = p - q
    nt = float(np.hypot(dx_[0], dx_[1]))
    if nt <= 1e-9:
        return False
    tx, ty = float(dx_[0] / nt), float(dx_[1] / nt)
    if min(p[0] - x0, x0 + (nx - 1) * dx - p[0],
           p[1] - y0, y0 + (ny - 1) * dx - p[1]) <= 1.5 * dx:
        return False
    ww = max(float(w), 2.0 * dx)
    m0, ev0 = _profile_evidence(z, p[0], p[1], tx, ty, ww, dx, x0, y0)
    if m0 is None or ev0.get("left_z") is None or ev0.get("right_z") is None:
        return False
    bank_ref = max(float(ev0["left_z"]), float(ev0["right_z"]))
    for k in range(1, int(round(CLOSED_END_REACH_W / CLOSED_END_STEP_W)) + 1):
        m = k * CLOSED_END_STEP_W
        xx = p[0] + tx * m * ww
        yy = p[1] + ty * m * ww
        if not (x0 <= xx <= x0 + (nx - 1) * dx and y0 <= yy <= y0 + (ny - 1) * dx):
            return False
        margin, ev = _profile_evidence(z, xx, yy, tx, ty, ww, dx, x0, y0)
        if margin is None:
            return False
        cz = ev["center_z"]
        T = max(tol_z, ZOC_A + ZOC_B * max(cz, 0.0)) if cz is not None else tol_z
        if margin <= T:
            return bool(cz is not None and cz <= bank_ref + T)
    return False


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
        # Geometry-only open-end extensions (evidence key extended=True) are
        # not part of the emitted cell corridor; clean against the original
        # core vertices so extension cannot drop or move supported cells.
        ev_all = a.get('evidence', [])
        core_i = [i for i, e in enumerate(ev_all) if not e.get('extended')]
        if not core_i:
            core_i = list(range(len(ev_all)))
        try:
            if len(core_i) < len(ev_all):
                pts_core = [a['points'][i] for i in core_i]
                w_core = [a['width_m'][i] for i in core_i]
                x, y, ww = _resample_axis(pts_core, w_core, dx)
            else:
                x, y, ww = _resample_axis(a['points'], a['width_m'], dx)
        except Exception:
            continue
        ii = np.rint((x - x0) / dx).astype(int)
        jj = np.rint((y - y0) / dx).astype(int)
        ok = (ii >= 0) & (ii < nx) & (jj >= 0) & (jj < ny)
        axis_mask[jj[ok], ii[ok]] = True
        st = [ev_all[i]['status'] for i in core_i]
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
    br_ids = None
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
                midx = np.nonzero(m)[0]
                li = np.nonzero(ok & (s < 0) & (lv == lev))[0]
                ri = np.nonzero(ok & (s > 0) & (lv == lev))[0]
                if len(li) and len(ri):
                    br_ids = (int(midx[li[0]]), int(midx[ri[0]]))
    return (ncen > 0 or lev is not None), ncen, lev, br_ids

def _contour_components(src):
    """Label source contour edges by connected component and measure loop shape.

    P^2/A is the dimensionless isoperimetric quotient of a closed contour loop:
    4*pi (12.57) for a circle, larger for an elongated loop.  Open or branching
    contours are not closed depressions and get closed=False.
    """
    from collections import defaultdict
    A, B, L = src['A'], src['B'], src['L']
    n = len(A)
    comp_of = np.full(n, -1, dtype=int)
    infos = []
    if n == 0:
        return comp_of, infos
    adj = defaultdict(list)
    keys = [None] * n
    valid = []
    for ei in range(n):
        lev = round(float(L[ei]), 6)
        ka = (lev, round(float(A[ei, 0]), 2), round(float(A[ei, 1]), 2))
        kb = (lev, round(float(B[ei, 0]), 2), round(float(B[ei, 1]), 2))
        keys[ei] = (ka, kb)
        if ka == kb or float(np.hypot(*(B[ei] - A[ei]))) <= 1e-9:
            continue
        valid.append(ei)
        adj[ka].append(ei); adj[kb].append(ei)
    seen_e = np.zeros(n, bool)
    cid = 0
    for ei in valid:
        if seen_e[ei]:
            continue
        # collect component edges by endpoint adjacency
        eset = set()
        stack = [ei]
        seen_e[ei] = True
        while stack:
            e = stack.pop()
            eset.add(e)
            for k in keys[e]:
                for e2 in adj[k]:
                    if not seen_e[e2]:
                        seen_e[e2] = True
                        stack.append(e2)
        # vertex degrees within component
        vdeg = defaultdict(int)
        for e in eset:
            ka, kb = keys[e]
            vdeg[ka] += 1; vdeg[kb] += 1
        closed = all(deg == 2 for deg in vdeg.values()) and len(eset) >= 3
        p2a = float('inf')
        lens_ratio = None
        if closed:
            # walk loop in order
            eadj = defaultdict(list)
            for e in eset:
                ka, kb = keys[e]
                eadj[ka].append((kb, e)); eadj[kb].append((ka, e))
            start = next(iter(vdeg))
            cur = start; un = set(eset); poly = [start]
            okwalk = True
            while un:
                nxt = None
                for v, e in eadj[cur]:
                    if e in un:
                        nxt = (v, e); break
                if nxt is None:
                    okwalk = False; break
                v, e = nxt
                un.remove(e); poly.append(v); cur = v
            if okwalk and cur == start and len(poly) >= 4:
                arr = np.array([(p[1], p[2]) for p in poly], dtype=float)
                if len(arr) > 1 and np.hypot(*(arr[-1] - arr[0])) < 1e-6:
                    arr = arr[:-1]
                per = float(sum(np.hypot(*(B[e] - A[e])) for e in eset))
                x = arr[:, 0]; y = arr[:, 1]
                area = 0.5 * abs(float(np.dot(x, np.roll(y, -1)) - np.dot(y, np.roll(x, -1))))
                if area > 1e-9:
                    p2a = per * per / area
                # Planform width profile of the closed contour loop along its
                # principal (long) axis: ratio of width at LENS_END_FRAC from
                # each end to the central width.  A lens/spindle (ellipse-like)
                # loop tapers broadly toward both ends; a parallel-sided channel
                # loop (capsule) keeps nearly full width there.
                if len(arr) >= 4:
                    cpt = arr.mean(0)
                    X = arr - cpt
                    try:
                        _, _, vt = np.linalg.svd(X, full_matrices=False)
                    except np.linalg.LinAlgError:
                        vt = None
                    if vt is not None:
                        ax = vt[0]
                        along = X @ ax
                        aperp = X @ vt[1]
                        a0 = float(along.min()); a1 = float(along.max())
                        Lmax = a1 - a0
                        Wmax = float(aperp.max() - aperp.min())
                        if Lmax > 1e-6 and Wmax > 1e-6:
                            nv = len(arr)

                            def _width_at(t):
                                vals = []
                                for ii in range(nv):
                                    p0 = X[ii]; p1 = X[(ii + 1) % nv]
                                    b0 = float(p0 @ ax); b1 = float(p1 @ ax)
                                    if abs(b1 - b0) <= 1e-12:
                                        continue
                                    if (b0 - t) * (b1 - t) <= 0.0:
                                        f = (t - b0) / (b1 - b0)
                                        if 0.0 <= f <= 1.0:
                                            q = p0 + f * (p1 - p0)
                                            vals.append(float(q @ vt[1]))
                                if len(vals) < 2:
                                    return None
                                return max(vals) - min(vals)

                            wc = _width_at(a0 + 0.5 * Lmax)
                            wl = _width_at(a0 + LENS_END_FRAC * Lmax)
                            wr = _width_at(a1 - LENS_END_FRAC * Lmax)
                            if (wc is not None and wl is not None and wr is not None
                                    and wc > 1e-9):
                                lens_ratio = float(min(wl, wr) / wc)
        for e in eset:
            comp_of[e] = cid
        infos.append(dict(closed=bool(closed), p2a=float(p2a), n=len(eset),
                          lens_ratio=lens_ratio))
        cid += 1
    return comp_of, infos


def _extend_open_end(z, pts, widths, side, dx, x0, y0, tol_z):
    """Trace a supported axis end a little further along the TIN trough when
    the end is open (does not rise to a bank wall within the closure probe).
    Geometry-only extension: new sections are reported as insufficient (no
    chart source evaluated here) and no cells are added.  Used so a channel
    that opens into deeper/equal water keeps its axis to the deeper water.
    """
    ny, nx = z.shape
    if len(pts) < 2:
        return [], [], []
    if side == 0:
        p = pts[0].copy(); q = pts[1]
        seq = [pts[0], pts[1]]
    else:
        p = pts[-1].copy(); q = pts[-2]
        seq = [pts[-1], pts[-2]]
    w = float(widths[0] if side == 0 else widths[-1])
    w = max(w, 2.0 * dx)
    d0 = p - q; n0 = float(np.hypot(d0[0], d0[1]))
    if n0 <= 1e-9:
        return [], [], []
    t = d0 / n0
    out_p, out_w, out_e = [], [], []
    max_steps = int(round(OPEN_EXT_REACH_W * w / dx))
    # only extend if the end is actually open under the same wall probe
    if _axis_end_closed(z, pts[0] if side == 0 else pts[-1],
                        pts[1] if side == 0 else pts[-2], w, dx, x0, y0, tol_z):
        return [], [], []
    cur = p.copy()
    for step in range(max_steps):
        nxt = cur + t * dx
        if not (x0 <= nxt[0] <= x0 + (nx - 1) * dx
                and y0 <= nxt[1] <= y0 + (ny - 1) * dx):
            break
        margin, ev = _profile_evidence(z, nxt[0], nxt[1], t[0], t[1], w, dx, x0, y0)
        if margin is None or ev.get("center_z") is None:
            break
        cz = ev["center_z"]
        T = max(tol_z, ZOC_A + ZOC_B * max(cz, 0.0))
        if margin <= 0.0:
            break
        # recenter across the trough using the width refinement offset
        w_new, off = _estimate_width(z, nxt[0], nxt[1], t[0], t[1], w, dx, x0, y0, 1e9)
        if np.isfinite(w_new) and w_new > 0 and abs(off) <= 0.75 * w:
            nv = np.array([-t[1], t[0]])
            nxt = nxt + nv * off
            w = float(np.clip(w_new, 2.0 * dx, 4.0 * w))
            margin, ev = _profile_evidence(z, nxt[0], nxt[1], t[0], t[1], w, dx, x0, y0)
            if margin is None:
                break
        # update tangent smoothly from the new step
        dvec = nxt - cur; dn = float(np.hypot(dvec[0], dvec[1]))
        if dn < 1e-9:
            break
        tn = dvec / dn
        t = (1.0 - OPEN_EXT_TURN) * t + OPEN_EXT_TURN * tn
        tnrm = float(np.hypot(t[0], t[1]))
        if tnrm <= 1e-9:
            break
        t = t / tnrm
        cur = nxt
        e = dict(ev)
        e.update(status="insufficient", margin_m=float(margin) if margin is not None else None,
                 threshold_m=float(T), source="none", n_centre_soundings=0,
                 bracket_level=None, extended=True)
        out_p.append([float(cur[0]), float(cur[1])])
        out_w.append(float(w))
        out_e.append(e)
    return out_p, out_w, out_e


def _fit_background_plane(z, dx, x0, y0):
    """Robust regional depth trend z ~ a + b*x + c*y (metres) fitted to finite
    TIN cells with iterative down-weighting of positive depth anomalies (the
    deep side of a channel or pit relative to the surrounding seabed trend)."""
    ny, nx = z.shape
    fin = np.isfinite(z)
    if fin.sum() < 16:
        return None
    gy, gx = np.mgrid[0:ny, 0:nx]
    X = x0 + gx * dx
    Y = y0 + gy * dx
    wgt = fin.astype(np.float64)
    coef = None
    for _ in range(6):
        A = np.stack([np.ones(int(fin.sum())), X[fin], Y[fin]], 1)
        w = wgt[fin]
        try:
            coef = np.linalg.lstsq(A * w[:, None], z[fin] * w, rcond=None)[0]
        except np.linalg.LinAlgError:
            return None
        res = z - (coef[0] + coef[1] * X + coef[2] * Y)
        med = float(np.nanmedian(res[fin]))
        mad = float(np.nanmedian(np.abs(res[fin] - med))) + 1e-9
        wgt = np.where(fin, 1.0 / (1.0 + np.maximum(res - med, 0.0) / (2.0 * mad)), 0.0)
    if coef is None or not np.isfinite(coef).all():
        return None
    return coef


def _axis_min_contour_dist(src, pts, dx):
    """Minimum distance (m) from any source contour edge to a candidate axis
    polyline (class P5 condition: no source isobath within 2 widths of axis)."""
    A, B = src['A'], src['B']
    if len(A) == 0:
        return float('inf')
    pts = np.asarray(pts, float)
    if len(pts) < 2:
        return float('inf')
    seg = np.diff(pts, axis=0)
    sl = np.hypot(seg[:, 0], seg[:, 1])
    cum = np.concatenate([[0.0], np.cumsum(sl)])
    total = float(cum[-1])
    if total <= 0:
        return float('inf')
    n_s = max(2, int(math.ceil(total / max(dx, 1e-6))) + 1)
    ss = np.linspace(0.0, total, n_s)
    ax = np.interp(ss, cum, pts[:, 0])
    ay = np.interp(ss, cum, pts[:, 1])
    # sample contour edges at endpoints and midpoint, then chunked nearest
    P = np.concatenate([A, B, 0.5 * (A + B)], axis=0)
    dmin = float('inf')
    for i in range(0, len(P), 2048):
        q = P[i:i + 2048]
        d2 = (q[:, 0:1] - ax[None, :]) ** 2 + (q[:, 1:2] - ay[None, :]) ** 2
        dmin = min(dmin, float(np.sqrt(d2.min())))
    return dmin


def _snd_end_closed(res_s, z, p, q, w, dx, x0, y0, tol_z, s_snd=0.0):
    """True iff the detrended bed anomaly ends within the closed-end probe.

    Probe length unit is max(bed width, median chart sounding spacing): the
    closure of a closed depression must not depend on the exact TIN-resolved
    width, which is a triangulated quantity smaller than the gap to the next
    chart soundings around a closed pit.
    """
    ny, nx = res_s.shape
    d = p - q
    nt = float(np.hypot(d[0], d[1]))
    if nt <= 1e-9:
        return False
    tx, ty = float(d[0] / nt), float(d[1] / nt)
    if min(p[0] - x0, x0 + (nx - 1) * dx - p[0],
           p[1] - y0, y0 + (ny - 1) * dx - p[1]) <= 1.5 * dx:
        return False
    ww = max(float(w), 2.0 * dx)
    wsnd = float(s_snd) if (np.isfinite(s_snd) and s_snd > 0) else 0.0
    wscale = max(ww, wsnd)
    for k in range(1, int(round(CLOSED_END_REACH_W / CLOSED_END_STEP_W)) + 1):
        m = k * CLOSED_END_STEP_W * wscale
        xx = p[0] + tx * m
        yy = p[1] + ty * m
        if not (x0 <= xx <= x0 + (nx - 1) * dx and y0 <= yy <= y0 + (ny - 1) * dx):
            return False
        an = float(_bilinear_scalar(res_s, np.array([xx]), np.array([yy]),
                                    x0, y0, dx, fill=np.nan)[0])
        if not np.isfinite(an):
            return False
        cz = float(_bilinear_scalar(z, np.array([xx]), np.array([yy]),
                                    x0, y0, dx, fill=np.nan)[0])
        T = max(tol_z, ZOC_A + ZOC_B * max(cz, 0.0)) if np.isfinite(cz) else tol_z
        if an <= T:
            return True
    return False


def _sounding_only_axis(z, src, scene, dx, x0, y0, tol_z):
    """Contour-free sounding-only channel candidate (class P5: relief smaller
    than the chart contour interval, no source isobath crosses the channel
    within 2 widths; observed only through chart soundings and the TIN).

    1. Fit a robust regional depth trend plane to the finite TIN grid
       (down-weighting positive depth anomalies).  The channel is a positive
       depth anomaly relative to that trend, not an absolute depth or a
       deepest-sounding point.
    2. Collect chart soundings deeper than the regional trend by more than the
       S-57 CATZOC A1 accuracy floor T = 0.5 m + 1 % depth.  Guard against
       uniformly mis-fitted charts (fraction of anomalous soundings <=
       SND_ANOM_FRAC) and require a minimum of 2.
    3. Order/cluster the anomalous soundings along their principal axis into a
       rough candidate polyline, resample at dx, then recentre every section on
       the bed of the local TIN anomaly relative to the regional trend (local
       maximum of the detrended anomaly across the axis normal).  This removes
       the bias of a tilted background, where the raw deepest trough merges
       with the deeper side.
    4. Width is the transverse extent of the bed anomaly above
       W_BED_WIDTH_FRAC (4/5) of the local peak anomaly relative to the
       background trend, clipped to >= 2 dx; a channel bed is the continuous
       depressed floor, not the outer triangulation ramp to sparse background
       soundings.
    5. Section evidence margin_m is the TIN centre depth anomaly relative to
       the regional trend (metres; bank_margin_m keeps the ordinary
       centre-minus-higher-bank value).  supported iff anomaly > T, weak iff
       0 < anomaly <= T (no cells), absent iff anomaly <= 0, insufficient iff
       missing TIN depth.  No decision uses a quantity below T.
    Returns (points, widths, evidence) or None.
    """
    ny, nx = z.shape
    fin = np.isfinite(z)
    if fin.sum() < 16 or len(src['snd']) < 2:
        return None
    coef = _fit_background_plane(z, dx, x0, y0)
    if coef is None:
        return None
    gy, gx = np.mgrid[0:ny, 0:nx]
    X = x0 + gx * dx
    Y = y0 + gy * dx
    plane = coef[0] + coef[1] * X + coef[2] * Y
    res_grid = z - plane
    res_s, _ = _blur_finite(res_grid, SND_RIDGE_SIGMA)
    snd = src['snd']
    zpl = coef[0] + coef[1] * snd[:, 0] + coef[2] * snd[:, 1]
    rsnd = snd[:, 2] - zpl
    T_snd = ZOC_A + ZOC_B * np.maximum(snd[:, 2], 0.0)
    an = snd[rsnd > T_snd]
    if len(an) < 2 or len(an) > SND_ANOM_FRAC * len(snd):
        return None
    pts = an[:, :2]
    m_snd = _median_nn(snd[:, :2])
    if not np.isfinite(m_snd) or m_snd <= 0:
        m_snd = 2.0 * dx
    c = pts.mean(0)
    try:
        _, _, vt = np.linalg.svd(pts - c, full_matrices=False)
    except np.linalg.LinAlgError:
        return None
    ax = vt[0]
    proj = (pts - c) @ ax
    order = np.argsort(proj)
    # cluster consecutive anomalous soundings closer than CLUSTER_SND_FRAC*s_snd along axis
    nodes = []
    cur = [order[0]]
    for k in order[1:]:
        if proj[k] - proj[cur[-1]] <= CLUSTER_SND_FRAC * m_snd:
            cur.append(k)
        else:
            nodes.append(pts[cur].mean(0))
            cur = [k]
    nodes.append(pts[cur].mean(0))
    if len(nodes) < 2:
        return None
    nodes = np.asarray(nodes, float)
    seg = np.diff(nodes, axis=0)
    seg_len = np.hypot(seg[:, 0], seg[:, 1])
    total = float(seg_len.sum())
    if total < MIN_AXIS_LEN_DX * dx:
        return None
    cum = np.concatenate([[0.0], np.cumsum(seg_len)])
    nseg = max(2, int(math.ceil(total / (DX_FRAC * dx))) + 1)
    ss = np.linspace(0.0, total, nseg)
    rs = np.stack([np.interp(ss, cum, nodes[:, 0]),
                   np.interp(ss, cum, nodes[:, 1])], 1)
    rs = _smooth_polyline(rs, PATH_SMOOTH)
    # Recentre sections on the local bed anomaly relative to the background
    # trend, not on the deepest sounding or the raw tilted trough.
    search_m = max(1.5 * m_snd, 3.0 * dx)
    for _ in range(SND_RECENTER_ITERS):
        tx, ty = _estimate_tangents(rs)
        new_rs = rs.copy()
        step_o = max(0.5 * dx, 1.0)
        n_o = int(math.ceil(search_m / step_o))
        offs = np.arange(-n_o, n_o + 1, dtype=float) * step_o
        for k in range(len(rs)):
            nvx, nvy = -ty[k], tx[k]
            # only recentre where the TIN resolves a significant bed anomaly;
            # on a chart where the channel is carried only by sparse soundings
            # (TIN is pure background), keep the sounding-defined polyline.
            z_here = float(_bilinear_scalar(z, np.array([rs[k, 0]]), np.array([rs[k, 1]]),
                                           x0, y0, dx, fill=np.nan)[0])
            T_here = (max(tol_z, ZOC_A + ZOC_B * max(z_here, 0.0))
                      if np.isfinite(z_here) else tol_z)
            xp = rs[k, 0] + nvx * offs
            yp = rs[k, 1] + nvy * offs
            vals = _bilinear_scalar(res_s, xp, yp, x0, y0, dx, fill=-1e9)
            if not np.isfinite(vals).any():
                continue
            imax = int(np.argmax(vals))
            if vals[imax] <= T_here:
                continue
            # only a local anomaly maximum (a bed, not a monotone slope away
            # from the sounding-defined axis) with significant trough contrast
            # may move the section.
            if imax <= 0 or imax >= len(vals) - 1:
                continue
            if not (np.isfinite(vals[imax - 1]) and np.isfinite(vals[imax + 1])):
                continue
            if vals[imax] < vals[imax - 1] or vals[imax] < vals[imax + 1]:
                continue
            left_vals = vals[:imax]
            right_vals = vals[imax + 1:]
            ldrop = (vals[imax] - float(np.min(left_vals))) if np.isfinite(left_vals).any() else 0.0
            rdrop = (vals[imax] - float(np.min(right_vals))) if np.isfinite(right_vals).any() else 0.0
            if max(ldrop, rdrop) <= 2.0 * T_here:
                continue
            off = float(offs[imax])
            y0_, y1_, y2_ = float(vals[imax - 1]), float(vals[imax]), float(vals[imax + 1])
            den = y0_ - 2.0 * y1_ + y2_
            if abs(den) > 1e-12:
                off += 0.5 * (y0_ - y2_) / den * step_o
            new_rs[k] = rs[k] + np.array([nvx, nvy]) * off
        rs = _smooth_polyline(new_rs, PATH_SMOOTH)
    tx, ty = _estimate_tangents(rs)
    w_span = max(2.0 * m_snd, 6.0 * dx)
    # Estimate bed width from the detrended anomaly profile at each section.
    widths = np.empty(len(rs), float)
    step_o = max(0.5 * dx, 1.0)
    w_snd0 = float(np.clip(2.0 * m_snd, 2.0 * dx, 1e9))
    for k in range(len(rs)):
        nvx, nvy = -ty[k], tx[k]
        span = max(w_span, 4.0 * dx)
        n_o = int(math.ceil(span / step_o))
        offs = np.arange(-n_o, n_o + 1, dtype=float) * step_o
        xp = rs[k, 0] + nvx * offs
        yp = rs[k, 1] + nvy * offs
        vals = _bilinear_scalar(res_grid, xp, yp, x0, y0, dx, fill=np.nan)
        z_here = float(_bilinear_scalar(z, np.array([rs[k, 0]]), np.array([rs[k, 1]]),
                                       x0, y0, dx, fill=np.nan)[0])
        T_here = (max(tol_z, ZOC_A + ZOC_B * max(z_here, 0.0))
                  if np.isfinite(z_here) else tol_z)
        if not np.isfinite(vals).any():
            widths[k] = 2.0 * dx
            continue
        # peak near centre (recentred bed)
        csel = np.abs(offs) <= max(dx, 1.0)
        cvals = vals[csel]
        if np.isfinite(cvals).any():
            peak = float(np.nanmax(cvals))
        else:
            peak = float(np.nanmax(vals))
        # significant trough contrast on at least one flank (a real bed
        # anomaly relative to the background trend, not a broad triangulation
        # swell around an isolated sounding)
        i0 = int(np.argmin(np.abs(offs)))
        if np.isfinite(vals).any():
            vmax_i = int(np.nanargmax(vals))
            ldrop = (peak - float(np.nanmin(vals[:vmax_i]))) if vmax_i > 0 and np.isfinite(vals[:vmax_i]).any() else 0.0
            rdrop = (peak - float(np.nanmin(vals[vmax_i + 1:]))) if vmax_i < len(vals) - 1 and np.isfinite(vals[vmax_i + 1:]).any() else 0.0
            contrast = max(ldrop, rdrop)
        else:
            contrast = 0.0
        if not np.isfinite(peak) or peak <= T_here or contrast <= 2.0 * T_here:
            # TIN does not resolve a significant channel cross-section here
            # (sparse soundings on a background plane): use the
            # sounding-spacing seeded width refinement on the raw TIN.
            w = w_snd0
            for _ in range(2):
                w_new, _off = _estimate_width(z, rs[k, 0], rs[k, 1], tx[k], ty[k], w,
                                              dx, x0, y0, 1e9)
                if np.isfinite(w_new) and w_new > 0:
                    w = float(np.clip(w_new, 2.0 * dx, 1.5 * w))
            widths[k] = w
            continue
        if not np.isfinite(peak) or peak <= 0.0:
            widths[k] = 2.0 * dx
            continue
        if not np.isfinite(vals[i0]) or vals[i0] < W_BED_WIDTH_FRAC * peak:
            # find nearest sample above threshold to 0
            ok_idx = np.where(np.isfinite(vals) & (vals >= W_BED_WIDTH_FRAC * peak))[0]
            if len(ok_idx) == 0:
                widths[k] = 2.0 * dx
                continue
            i0 = int(ok_idx[np.argmin(np.abs(offs[ok_idx]))])
        thr = W_BED_WIDTH_FRAC * peak
        l = i0
        while l > 0 and np.isfinite(vals[l - 1]) and vals[l - 1] >= thr:
            l -= 1
        r_ = i0
        while r_ < len(vals) - 1 and np.isfinite(vals[r_ + 1]) and vals[r_ + 1] >= thr:
            r_ += 1
        w_est = float(offs[r_] - offs[l])
        if not np.isfinite(w_est) or w_est <= 0:
            w_est = 2.0 * dx
        widths[k] = float(np.clip(w_est, 2.0 * dx, max(4.0 * w_span, 4.0 * dx)))
    # light along-axis median smoothing of width (3 samples)
    if len(widths) >= 3:
        ws = widths.copy()
        for k in range(1, len(widths) - 1):
            ws[k] = float(np.median(widths[k - 1:k + 2]))
        widths = ws
    evid = []
    for k in range(len(rs)):
        w = widths[k]
        margin, ev = _profile_evidence(z, rs[k, 0], rs[k, 1], tx[k], ty[k], w, dx, x0, y0)
        cz = ev.get("center_z")
        if cz is None:
            cz = _bilinear_scalar(z, np.array([rs[k, 0]]), np.array([rs[k, 1]]), x0, y0, dx, fill=np.nan)
            cz = float(cz[0]) if np.isfinite(cz[0]) else None
            if cz is not None:
                ev["center_z"] = cz
        anom = float(_bilinear_scalar(res_s, np.array([rs[k, 0]]), np.array([rs[k, 1]]), x0, y0, dx, fill=np.nan)[0])
        T = max(tol_z, ZOC_A + ZOC_B * max(cz, 0.0)) if cz is not None else tol_z
        con, ncen, lev, br_ids = (False, 0, None, None)
        if margin is not None and cz is not None:
            con, ncen, lev, br_ids = _section_source(
                src, rs[k], np.array([tx[k], ty[k]]), w, cz,
                ev["left_z"], ev["right_z"], ev["relief_m"], dx, m_snd)
        ev.update(threshold_m=float(T), n_centre_soundings=int(ncen),
                  bracket_level=lev, source=('sounding' if ncen > 0 else 'anchored'),
                  anchored=True, bank_margin_m=(float(margin) if margin is not None else None))
        ev["margin_m"] = float(anom) if np.isfinite(anom) else None
        if not np.isfinite(anom) or cz is None:
            ev["status"] = "insufficient"
        elif anom <= 0.0:
            ev["status"] = "absent"
        elif anom > T:
            ev["status"] = "supported"
        else:
            ev["status"] = "weak"
        evid.append(ev)
    return rs, widths, evid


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
    comp_of, comp_infos = _contour_components(src)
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
                con, ncen, lev, br_ids = False, 0, None, None
            else:
                con, ncen, lev, br_ids = _section_source(
                    src, rs[k], np.array([tx[k], ty[k]]), w, cz,
                    ev["left_z"], ev["right_z"], ev["relief_m"], dx, s_snd)
            ev.update(threshold_m=float(T), n_centre_soundings=int(ncen), bracket_level=lev,
                      source=('sounding' if ncen > 0 else ('bracket' if lev is not None else 'none')))
            if br_ids is not None and len(comp_of):
                ev["bracket_comp"] = [int(comp_of[e]) for e in br_ids]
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

        def _both_supported_ends_closed():
            # Test TIN closure at the endpoints of the supported run (ignore
            # unsupported ridge-path tails that can wander to the scene edge).
            s0 = int(np.argmax(sup)); s1 = len(sup) - 1 - int(np.argmax(sup[::-1]))
            q0 = s0 + 1 if s0 + 1 < len(rs) else max(0, s0 - 1)
            q1 = s1 - 1 if s1 - 1 >= 0 else min(len(rs) - 1, s1 + 1)
            c0 = _axis_end_closed(z, rs[s0], rs[q0], widths[s0], dx, x0, y0, tol_z)
            c1 = _axis_end_closed(z, rs[s1], rs[q1], widths[s1], dx, x0, y0, tol_z)
            if c0 and c1:
                return True
            return False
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
        # Centre-depth continuity gate (class-based): a chain of separate closed
        # pits repeats the trough between depressions, so its centre depth is not
        # continuous between closed depressions.  An interior measured gap where
        # every section has finite TIN evidence but is not significantly deeper
        # than the banks is a return to bank level; reject when the gap centre is
        # also shallower than the adjacent supported lobes by >= HUMP_FRAC of the
        # local relief.  Missing / unconstrained depth is not a bank return.
        closed_chain = False
        for (a0_, b0_), (a1_, b1_) in zip(runs[:-1], runs[1:]):
            gap = list(range(b0_ + 1, a1_))
            if not gap:
                continue
            ok_gap = True
            for q in gap:
                e = evid[q]
                mg = e.get("margin_m")
                # A bank-level return must be statistically indistinguishable
                # from bank level on BOTH sides: margin (centre vs higher
                # bank) and relief (centre vs lower bank) both <= significance
                # threshold T = max(0.02*z_rng, 0.5 m + 1% depth) (CATZOC A1).
                # A low-relief continuous channel can have a weak margin when
                # one bank is higher, but still has significant relief; only a
                # near-level saddle between separate closed pits has both
                # below T.
                thr = float(e.get("threshold_m", 0.0))
                rl = e.get("relief_m")
                lim_sig = GAP_SIG_FRAC * max(thr, 0.0)
                if mg is None or e.get("center_z") is None or rl is None:
                    ok_gap = False
                    break
                # A bank-level return is either a non-trough section
                # (margin <= 0: the centre is not deeper than its higher
                # bank, which also covers a rim flanked by deeper pits) or a
                # cross-section indistinguishable from flat on both sides
                # (|margin| and |relief| <= T).  A weak but significant trough
                # (0 < margin <= T with relief > T) is still inside one
                # channel and is not a return.
                is_return = (float(mg) <= 0.0 or
                             (float(mg) <= lim_sig and abs(float(rl)) <= lim_sig))
                if not is_return:
                    ok_gap = False
                    break
            if not ok_gap:
                continue
            vals = [0.0 for _ in gap]
            rels = []
            peaks = []
            for lo_, hi_ in ((a0_, b0_), (a1_, b1_)):
                zs_ = [evid[k]["center_z"] for k in range(lo_, hi_ + 1)
                       if evid[k]["center_z"] is not None]
                rr_ = [abs(evid[k]["relief_m"]) for k in range(lo_, hi_ + 1)
                       if evid[k]["relief_m"] is not None]
                if zs_:
                    peaks.append(max(zs_))
                if rr_:
                    rels.append(float(np.median(rr_)))
            if len(peaks) == 2 and rels:
                gap_z = float(np.median([evid[q]["center_z"] for q in gap]))
                rel_g = float(np.median(rels))
                if min(peaks) - gap_z >= HUMP_FRAC * max(rel_g, 1e-9):
                    closed_chain = True
                    break
        if closed_chain:
            continue
        # Compact closed-isobath gate (class-based): a channel is constrained by
        # elongated isobaths (its bracket loop runs along the channel); a closed
        # pit / basin is surrounded by compact closed contour loops.  Reject when
        # every closed isobath loop that brackets supported sections of the axis
        # is compact by the dimensionless isoperimetric quotient P^2/A (circle =
        # 4*pi); open or branching contours are not closed depressions.
        br_any = False
        br_all_compact = True
        br_all_closed = True
        for k in range(len(evid)):
            if not sup[k]:
                continue
            cids = evid[k].get("bracket_comp")
            if not cids:
                continue
            br_any = True
            for c in cids:
                if c < 0 or c >= len(comp_infos):
                    br_all_compact = False; br_all_closed = False; break
                info_c = comp_infos[c]
                if not info_c["closed"]:
                    br_all_closed = False
                if (not info_c["closed"]) or info_c["p2a"] >= COMPACT_RATIO:
                    br_all_compact = False
            # keep scanning for br_all_closed even after compact fails
        if br_any and br_all_compact:
            continue
        # Enclosed-hollow planform gate (class-based): when every isobath
        # bracketing the supported sections is a closed loop, the axis lies
        # inside a fully enclosed hollow (no open outlet contour).  Each
        # bracketing closed contour loop is a cross-section of the hollow's
        # planform.  A channel has near-parallel banks: its enclosing contour
        # is stadium/capsule-shaped and keeps full width at LENS_END_FRAC from
        # both ends along its long axis.  A closed depression (smooth bowl or
        # flat-floored elongated pit) has a lens/spindle planform: every loop
        # is ellipse-like and tapers broadly toward both ends.  Reject an
        # enclosed hollow only when EVERY bracketing closed loop is lens-like
        # (end/centre contour width < LENS_SHAPE_MIN); an outer elongated
        # channel loop or any open contour keeps the axis.
        if br_any and br_all_closed:
            all_lens = True
            seen_cids = set()
            for k in range(len(evid)):
                if not sup[k]:
                    continue
                for c in (evid[k].get("bracket_comp") or []):
                    c = int(c)
                    if c in seen_cids:
                        continue
                    seen_cids.add(c)
                    if c < 0 or c >= len(comp_infos):
                        all_lens = False; break
                    lr = comp_infos[c].get("lens_ratio")
                    if lr is None or not np.isfinite(lr) or lr >= LENS_SHAPE_MIN:
                        all_lens = False; break
                if not all_lens:
                    break
            if all_lens and seen_cids:
                # A channel is open at least at one end (connects to deeper
                # or equal water / leaves the scene), so the opened-hollow
                # planform test may reject only a TIN-closed trough whose
                # depth returns to bank level at BOTH axis ends within T.
                if _both_supported_ends_closed():
                    continue
        # Enclosed closed-depression gate (class-based).  A channel is open at
        # least at one end (connects to deeper/equal water or leaves the scene);
        # the negative classes are closed flat-bottom pits / smooth closed
        # elongated depressions of aspect 1-10, enclosed by closed isobaths.
        # Reject only when every isobath loop bracketing the supported axis is
        # a closed loop (unrelated open background contours in the chart do
        # not make a pit open), the TIN trough returns to bank level at both
        # axis ends (centre rises to the bank within significance T), and the
        # supported axis aspect is in the closed-depression range (<=
        # CLOSED_PIT_ASPECT_MAX = 14, above the class bound 10).  Enclosed
        # channels with an open outlet isobath, an open TIN end (boundary,
        # deeper/equal water or missing depth), or a long aspect (real
        # channels, e.g. shallow_real aspect ~28) are kept.
        if br_any and br_all_closed:
            sup_len_g = float(np.sum(seglen[sup[:-1] & sup[1:]]))
            w_g = float(np.median(widths[sup]))
            aspect_g = sup_len_g / max(w_g, dx)
            if aspect_g <= CLOSED_PIT_ASPECT_MAX:
                if _both_supported_ends_closed():
                    continue
        # Contour-free sounding-only closed pit (rH class extension): when the
        # chart's contour interval resolves no closed loop at all, a closed
        # flat-bottom pit is not enclosed by any isobath; reject it when the
        # full TIN ridge path ends rise to bank level at both ends and the
        # supported aspect is in the closed-pit range.  Real charts and
        # background closed loops are unaffected because a closed contour
        # component exists there.
        if not any(bool(ci.get('closed')) for ci in comp_infos):
            sup_len_g = float(np.sum(seglen[sup[:-1] & sup[1:]]))
            w_g = float(np.median(widths[sup]))
            aspect_g = sup_len_g / max(w_g, dx)
            if aspect_g <= CLOSED_PIT_ASPECT_MAX:
                f0 = _axis_end_closed(z, rs[0], rs[1], widths[0], dx, x0, y0, tol_z)
                f1 = _axis_end_closed(z, rs[-1], rs[-2], widths[-1], dx, x0, y0, tol_z)
                if f0 and f1:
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
        # Geometry-only open-end extension along the TIN trough: when a
        # supported end is open (deeper/equal water, not a TIN wall), trace the
        # trough a short way into that water so the axis reaches the opening.
        # Gates and cells above are unchanged; added sections are insufficient.
        ext_p0, ext_w0, ext_e0 = _extend_open_end(z, rs, widths, 0, dx, x0, y0, tol_z)
        ext_p1, ext_w1, ext_e1 = _extend_open_end(z, rs, widths, 1, dx, x0, y0, tol_z)
        if ext_p0 or ext_p1:
            pts_out = rs.tolist()
            w_out = [float(v) for v in widths]
            e_out = list(evid)
            if ext_p0:
                pts_out = [list(map(float, p)) for p in reversed(ext_p0)] + pts_out
                w_out = [float(v) for v in reversed(ext_w0)] + w_out
                e_out = list(reversed(ext_e0)) + e_out
            if ext_p1:
                pts_out = pts_out + [list(map(float, p)) for p in ext_p1]
                w_out = w_out + [float(v) for v in ext_w1]
                e_out = e_out + ext_e1
        else:
            pts_out = rs.tolist()
            w_out = [float(v) for v in widths]
            e_out = list(evid)
        axis = dict(points=pts_out, width_m=w_out,
                    evidence=e_out)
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
    # Sounding-only contour-free channels (P5 class extension, rH/rI): when the
    # chart's contours resolve no closed loop of consequence (all closed
    # components <16 edges; a small closed loop around one deep sounding is
    # allowed), the sounding-anchored bed-anomaly generator is the primary
    # detector: a channel whose relief is smaller than the contour interval is
    # visible only through chart soundings and the TIN, and on a tilted
    # background the raw TIN ridge is shifted toward the deep side.  If the
    # generator yields a valid open channel that passes the class gates it
    # replaces any raw ridge path on this contour-free chart; otherwise the
    # standard ridge axes stay.  A TIN-closed candidate of closed-depression
    # aspect is rejected.
    if (len(src['snd']) >= 2
            and all((not ci.get('closed')) or int(ci.get('n', 0)) < CLOSED_COMP_SMALL_N
                    for ci in comp_infos)):
        cand = _sounding_only_axis(z, src, scene, dx, x0, y0, tol_z)
        if cand is not None:
            rs_c, w_c, ev_c = cand
            st_c = [e['status'] for e in ev_c]
            sup_c = np.array([s == 'supported' for s in st_c], bool)
            if sup_c.any():
                seg_c = np.hypot(np.diff(rs_c[:, 0]), np.diff(rs_c[:, 1]))
                sup_len_c = float(np.sum(seg_c[sup_c[:-1] & sup_c[1:]]))
                med_w_c = float(np.median(w_c[sup_c]))
                if sup_len_c >= MIN_AXIS_LEN_DX * dx and sup_len_c >= MIN_ASPECT * max(med_w_c, dx):
                    coef_c = _fit_background_plane(z, dx, x0, y0)
                    if coef_c is not None:
                        gy_c, gx_c = np.mgrid[0:ny, 0:nx]
                        res_c = z - (coef_c[0] + coef_c[1] * (x0 + gx_c * dx)
                                     + coef_c[2] * (y0 + gy_c * dx))
                        res_cs, _ = _blur_finite(res_c, SND_RIDGE_SIGMA)
                    else:
                        res_cs = z
                    s0_c = int(np.argmax(sup_c))
                    s1_c = len(sup_c) - 1 - int(np.argmax(sup_c[::-1]))
                    q0_c = min(len(rs_c) - 1, s0_c + 1)
                    q1_c = max(0, s1_c - 1)
                    closed_c = (_snd_end_closed(res_cs, z, rs_c[s0_c], rs_c[q0_c],
                                                med_w_c, dx, x0, y0, tol_z, s_snd)
                                and _snd_end_closed(res_cs, z, rs_c[s1_c], rs_c[q1_c],
                                                    med_w_c, dx, x0, y0, tol_z, s_snd))
                    asp_c = sup_len_c / max(med_w_c, dx)
                    if not (closed_c and asp_c <= CLOSED_PIT_ASPECT_MAX):
                        # The sounding-only generator may replace an existing
                        # raw ridge axis only under the P5 class condition: no
                        # source isobath within 2 widths of the candidate axis
                        # (relief smaller than the contour interval).  If the
                        # chart resolves isobaths near the axis, the standard
                        # contour/sounding evidence path stays primary.
                        replace_ok = (not axes_out)
                        if not replace_ok:
                            cdist = _axis_min_contour_dist(src, rs_c, dx)
                            replace_ok = cdist > med_w_c
                        if replace_ok:
                            axes_out = []
                            cells[:] = False
                            axes_out.append(dict(points=rs_c.tolist(),
                                                 width_m=[float(v) for v in w_c],
                                                 evidence=ev_c))
                            k_ = 0; n_ = len(rs_c)
                            while k_ < n_:
                                if not sup_c[k_]:
                                    k_ += 1; continue
                                k0_ = k_
                                while k_ + 1 < n_ and sup_c[k_ + 1]:
                                    k_ += 1
                                k1_ = k_
                                if k1_ > k0_:
                                    _rasterize_run(rs_c[k0_:k1_ + 1], w_c[k0_:k1_ + 1],
                                                   (ny, nx), dx, x0, y0, cells)
                                k_ += 1
    # Data-gap bridging (class-based): missing depth (NaN z_p1) can cut a
    # through-going channel into aligned fragments.  Two supported/weak trough
    # endpoints whose outward tangents align with each other and with the gap
    # vector, separated by <= BRIDGE_GAP_W median widths and by at least one
    # non-finite TIN depth cell, are one channel axis: connect their geometry
    # and re-evaluate evidence along the bridge (missing-depth sections stay
    # 'insufficient'; cells are still only emitted on finite-depth cells).
    if len(axes_out) >= 2 and not np.isfinite(z).all():
        def _end_info(a, side):
            pts_ = np.asarray(a['points'], float)
            ev_ = a['evidence']; w_ = np.asarray(a['width_m'], float)
            if side == 0:
                p_ = pts_[0]
                q_ = pts_[1] if len(pts_) > 1 else pts_[0]
                out_ = p_ - q_
                st_ = ev_[0]['status']
            else:
                p_ = pts_[-1]
                q_ = pts_[-2] if len(pts_) > 1 else pts_[-1]
                out_ = p_ - q_
                st_ = ev_[-1]['status']
            nrm_ = np.hypot(out_[0], out_[1])
            if nrm_ <= 1e-9:
                return None
            return dict(p=p_, out=out_ / nrm_, st=st_,
                        w=float(w_[0] if side == 0 else w_[-1]))
        merged_any = True
        while merged_any and len(axes_out) >= 2:
            merged_any = False
            best = None
            for ia in range(len(axes_out)):
                for ib in range(ia + 1, len(axes_out)):
                    for sa in (0, 1):
                        ea = _end_info(axes_out[ia], sa)
                        if ea is None or ea['st'] not in ('supported', 'weak'):
                            continue
                        for sb in (0, 1):
                            eb = _end_info(axes_out[ib], sb)
                            if eb is None or eb['st'] not in ('supported', 'weak'):
                                continue
                            gap = eb['p'] - ea['p']
                            dgap = float(np.hypot(gap[0], gap[1]))
                            wmed_g = 0.5 * (ea['w'] + eb['w'])
                            if dgap <= 1e-6 or dgap > BRIDGE_GAP_W * max(wmed_g, dx):
                                continue
                            gd = gap / dgap
                            if (float(np.dot(ea['out'], gd)) < BRIDGE_GAP_COS
                                    or float(np.dot(eb['out'], -gd)) < BRIDGE_GAP_COS
                                    or float(np.dot(ea['out'], -eb['out'])) < BRIDGE_GAP_COS):
                                continue
                            # require missing TIN depth on the chord (data gap)
                            ss_ = np.linspace(0.0, dgap, max(3, int(np.ceil(dgap / max(dx * 0.5, 1e-6))) + 1))[1:-1]
                            zc_ = _bilinear_scalar(z, ea['p'][0] + gd[0] * ss_,
                                                   ea['p'][1] + gd[1] * ss_, x0, y0, dx, fill=np.nan)
                            if np.isfinite(zc_).all():
                                continue
                            if best is None or dgap < best[0]:
                                best = (dgap, ia, sa, ib, sb, ea, eb, gd)
            if best is None:
                break
            dgap, ia, sa, ib, sb, ea, eb, gd = best
            A_ax = axes_out[ia]; B_ax = axes_out[ib]
            Ap = np.asarray(A_ax['points'], float); Aw = np.asarray(A_ax['width_m'], float)
            Ae = list(A_ax['evidence'])
            Bp = np.asarray(B_ax['points'], float); Bw = np.asarray(B_ax['width_m'], float)
            Be = list(B_ax['evidence'])
            if sa == 0:   # reverse A so its connecting end is last
                Ap = Ap[::-1]; Aw = Aw[::-1]; Ae = Ae[::-1]
            if sb == 1:   # reverse B so its connecting end is first
                Bp = Bp[::-1]; Bw = Bw[::-1]; Be = Be[::-1]
            pA = Ap[-1]; pB = Bp[0]; wA = float(Aw[-1]); wB = float(Bw[0])
            nb = max(1, int(np.ceil(dgap / (DX_FRAC * dx))) - 1)
            add_p = []; add_w = []; add_e = []
            for q in range(1, nb + 1):
                t = q / float(nb + 1)
                px = pA[0] + t * (pB[0] - pA[0])
                py = pA[1] + t * (pB[1] - pA[1])
                wq = wA + t * (wB - wA)
                margin, ev = _profile_evidence(z, px, py, gd[0], gd[1], wq, dx, x0, y0)
                cz = ev["center_z"]
                T = (max(tol_z, ZOC_A + ZOC_B * max(cz, 0.0))
                     if cz is not None else tol_z)
                if margin is None:
                    con, ncen, lev, br_ids = False, 0, None, None
                else:
                    con, ncen, lev, br_ids = _section_source(
                        src, np.array([px, py]), gd, wq, cz,
                        ev["left_z"], ev["right_z"], ev["relief_m"], dx, s_snd)
                ev.update(threshold_m=float(T), n_centre_soundings=int(ncen),
                          bracket_level=lev,
                          source=('sounding' if ncen > 0 else ('bracket' if lev is not None else 'none')))
                if margin is None:
                    ev["status"] = "insufficient"
                elif margin <= 0.0:
                    ev["status"] = "absent"
                elif not con:
                    ev["status"] = "insufficient"
                    ev["unconstrained"] = bool(margin > T)
                elif margin > T:
                    ev["status"] = "supported"
                else:
                    ev["status"] = "weak"
                add_p.append([px, py]); add_w.append(float(wq)); add_e.append(ev)
            P_all = np.vstack([Ap, np.asarray(add_p, float).reshape(-1, 2), Bp]) if add_p else np.vstack([Ap, Bp])
            W_all = np.concatenate([Aw, np.asarray(add_w, float), Bw])
            E_all = Ae + add_e + Be
            new_ax = dict(points=P_all.tolist(), width_m=[float(v) for v in W_all], evidence=E_all)
            # remove merged pair and insert merged axis (keep deterministic order by min index)
            lo, hi = min(ia, ib), max(ia, ib)
            axes_out.pop(hi); axes_out.pop(lo)
            axes_out.insert(lo, new_ax)
            merged_any = True
        # Rebuild cells from final (merged) axes' supported runs
        cells = np.zeros((ny, nx), dtype=bool)
        for a in axes_out:
            pts_ = np.asarray(a['points'], float)
            ws_ = np.asarray(a['width_m'], float)
            st_ = [e['status'] for e in a['evidence']]
            sup_ = np.array([s == ('supported' if not INCLUDE_WEAK else s in ('supported', 'weak'))
                             for s in st_], bool)
            k_ = 0; n_ = len(pts_)
            while k_ < n_:
                if not sup_[k_]:
                    k_ += 1; continue
                k0_ = k_
                while k_ + 1 < n_ and sup_[k_ + 1]:
                    k_ += 1
                k1_ = k_
                if k1_ > k0_:
                    _rasterize_run(pts_[k0_:k1_ + 1], ws_[k0_:k1_ + 1], (ny, nx),
                                   dx, x0, y0, cells)
                k_ += 1
    if CLEAN_AXISLESS:
        cells = _clean_cells(axes_out, cells, dx, x0, y0)
    # Cells are a depth claim: never emit on a cell whose TIN depth is missing.
    cells = cells & np.isfinite(z)
    return dict(axes=axes_out, cells=cells)
