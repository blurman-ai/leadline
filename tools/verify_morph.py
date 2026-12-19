#!/usr/bin/env python3
"""Independent morphological verification battery (orchestrator-written, not the agent's).

Tests derived from hydrographic definitions (IHO S-32 / IALA / S-101 CATSEA):
- channel: cross-section perpendicular to axis is deepest AT axis, flanks rise on BOTH sides
  ('restricted on either side by shallow water'); width uniform along axis; elongated.
- pit: closed depression — ring at ~1.5x radius is shallower on all azimuths (closure test).
- bank: closed elevation — ring deeper on all azimuths (inverted closure test).
Verdicts: PASS / FAIL / INSUFFICIENT (<8 soundings) / EMPTY-OK / EMPTY-?.
"""
import os, sys, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chartio import parse_chart

BATTERY_VERSION = ('1.2.1 (2026-12-18; closure/cross-axis detrend sigma = 2 x object radius in cells; '
                   'run_battery registers nonzero TSV x0/y0 origins for wall/DEPARE lookups)')


def gblur(z, sigma, nanval=0.0):
    """separable gaussian blur, NaN-aware (replaces nan with nanval weighted)."""
    r = max(1, int(round(3 * sigma)))
    x = np.arange(-r, r + 1)
    g = np.exp(-0.5 * (x / sigma) ** 2); g /= g.sum()
    zf = np.where(np.isfinite(z), z, 0.0)
    wf = np.isfinite(z).astype(float)
    def conv1(a, axis):
        pad = [(0, 0)] * a.ndim; pad[axis] = (r, r)
        ap = np.pad(a, pad, mode='edge')
        out = np.zeros_like(a)
        for k in range(2 * r + 1):
            sl = [slice(None)] * a.ndim
            sl[axis] = slice(k, k + a.shape[axis])
            out += g[k] * ap[tuple(sl)]
        return out
    num = conv1(conv1(zf, 0), 1); den = conv1(conv1(wf, 0), 1)
    return np.where(den > 1e-9, num / np.maximum(den, 1e-9), nanval)

def components(mask):
    lab = np.zeros(mask.shape, int); n = 0
    for seed in zip(*np.where(mask)):
        j, i = seed
        if lab[j, i]: continue
        n += 1; stack = [(j, i)]; lab[j, i] = n
        while stack:
            y0, x0 = stack.pop()
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    y1, x1 = y0+dy, x0+dx
                    if 0 <= y1 < mask.shape[0] and 0 <= x1 < mask.shape[1] and mask[y1, x1] and not lab[y1, x1]:
                        lab[y1, x1] = n; stack.append((y1, x1))
    return lab, n

def dist_in(m):
    d = np.zeros(m.shape, float); cur = m.copy()
    while cur.any():
        d += cur.astype(float)
        e = cur.copy()
        e[1:, :] &= cur[:-1, :]; e[:-1, :] &= cur[1:, :]; e[:, 1:] &= cur[:, :-1]; e[:, :-1] &= cur[:, 1:]
        cur = e
    return d

def channel_crossprofile(z, comp, dx):
    """Sample cross-sections perpendicular to the PCA axis of comp; fraction where the
    axis median depth exceeds the deeper of the two flank medians (axis deepest relative
    to BOTH flanks). Section centres are the mask centroid per slice, not an arbitrary
    boundary cell, so an embedded bank or a mask edge does not shift the cross-section."""
    ys, xs = np.where(comp)
    if len(ys) < 30:
        return None
    pts = np.c_[xs * dx, ys * dx].astype(float)
    mu = pts.mean(0)
    pts = pts - mu
    _, _, vt = np.linalg.svd(pts, full_matrices=False)
    axis, perp = vt[0], vt[1]
    t = pts @ axis
    w = pts @ perp
    edges = np.quantile(t, np.linspace(0, 1, 26))
    scores = []
    for a, b in zip(edges[:-1], edges[1:]):
        sel = (t >= a) & (t <= b)
        if sel.sum() < 8:
            continue
        ws = w[sel]
        wc = 0.5 * (ws.min() + ws.max())
        halfw = max(0.5 * (ws.max() - ws.min()), 2 * dx)
        axz = z[ys[sel], xs[sel]]
        axz = axz[np.isfinite(axz)]
        if axz.size < 3:
            continue
        fl = {}
        for side in (-1.0, 1.0):
            vals = []
            for s in np.linspace(1.0 * halfw, 2.5 * halfw, 9):
                px = mu[0] + axis[0] * (0.5 * (a + b)) + perp[0] * (wc + side * s)
                py = mu[1] + axis[1] * (0.5 * (a + b)) + perp[1] * (wc + side * s)
                x2 = int(round(px / dx)); y2 = int(round(py / dx))
                if 0 <= x2 < z.shape[1] and 0 <= y2 < z.shape[0] and np.isfinite(z[y2, x2]):
                    vals.append(z[y2, x2])
            fl[side] = vals
        if len(fl[-1.0]) >= 3 and len(fl[1.0]) >= 3:
            scores.append(float(np.median(axz) - max(np.median(fl[-1.0]), np.median(fl[1.0]))))
    if len(scores) < 4:
        return None
    frac = float(np.mean([v > 0.5 for v in scores]))
    return frac, len(scores), float(np.median(scores))

DETREND_SIGMA_PER_RADIUS = 2.0


def _detrend_sigma(r_cells):
    # v1.1 computed max(2, r_cells / dx_metres): a unit error that pinned sigma at 2 cells
    # (a high-pass that erases the relief of any object wider than a few cells)
    return max(2.0, DETREND_SIGMA_PER_RADIUS * r_cells)


def closure_test(z, comp, dx, deeper=True):
    """ring at dilation ~0.8x object radius; fraction of ring cells shallower/deeper than comp core.
    Comparison is on the DETRENDED surface (z minus broad gaussian background at scale ~2x object
    radius) so that objects embedded in regional slopes are tested against their local trend,
    not absolute depth."""
    dtr = dist_in(comp)*dx
    core = comp & (dtr >= np.percentile(dtr[dtr > 0], 50))
    r = max(2, int(round(np.sqrt(comp.sum()/np.pi) * 0.8)))
    g = comp.copy()
    for _ in range(r):
        m = g.copy()
        g[:-1] |= m[1:]; g[1:] |= m[:-1]; g[:, :-1] |= m[:, 1:]; g[:, 1:] |= m[:, :-1]
    ring = g & ~comp
    sig = _detrend_sigma(r)
    zr_surf = z - gblur(z, sig)
    zc = zr_surf[core]; zr2 = zr_surf[ring & np.isfinite(z)]
    if zc.size < 4 or zr2.size < 10: return None
    cm = np.nanmedian(zc)
    frac = float(np.mean(zr2 < cm)) if deeper else float(np.mean(zr2 > cm))
    return frac, int(zr2.size), float(cm)


def shell_contrast(z, comp, deeper=True, width=4):
    """Boundary contrast: fraction of cells in a width-cell shell outside comp that are
    shallower (pit) / deeper (bank) than the median depth of a width-cell shell inside
    comp. Catches a flooded mask: dilation into water of the same depth flattens the
    inner/outer contrast while the scale-relative closure ring still passes."""
    dtr = dist_in(comp)
    inner = comp & (dtr <= width)
    g = comp.copy()
    for _ in range(width):
        m = g.copy()
        g[:-1] |= m[1:]; g[1:] |= m[:-1]; g[:, :-1] |= m[:, 1:]; g[:, 1:] |= m[:, :-1]
    outer = g & ~comp & np.isfinite(z)
    if inner.sum() < 4 or outer.sum() < 4:
        return None
    zi = float(np.nanmedian(z[inner]))
    zo = z[outer]
    if deeper:  # pit: outside shallower than core
        return float(np.mean(zo < zi)), int(outer.sum())
    return float(np.mean(zo > zi)), int(outer.sum())


def crossaxis_closure(z, comp, dx, deeper=True):
    """For elongated objects: sample cross-sections along PCA axis (as in channel flank test);
    fraction of sections where the object core is shallower (bank) / deeper (pit) than BOTH flanks
    on the detrended surface. Correct test for ridge-like banks / trough-like pits that can never
    close on all azimuths because deep water lies at their axis ends."""
    ys, xs = np.where(comp)
    if len(ys) < 30:
        return None
    pts = np.c_[xs * dx, ys * dx].astype(float)
    pts -= pts.mean(0)
    _, _, vt = np.linalg.svd(pts, full_matrices=False)
    axis, perp = vt[0], vt[1]
    t = pts @ axis
    dtr = dist_in(comp) * dx
    sig = _detrend_sigma(max(2, int(round(np.sqrt(comp.sum() / np.pi) * 0.8))))
    zt = z - gblur(z, sig)
    order = np.argsort(t)
    scores = []
    for k in range(3, len(order) - 3, max(1, len(order) // 20)):
        idx = order[k]
        cx, cy = int(round(xs[idx])), int(round(ys[idx]))
        halfw = max(dtr[cy, cx], 2 * dx)
        zs, pos = [], []
        for s in np.linspace(-2.5 * halfw, 2.5 * halfw, 21):
            x2 = int(round(cx + perp[0] * s / dx)); y2 = int(round(cy + perp[1] * s / dx))
            if 0 <= x2 < z.shape[1] and 0 <= y2 < z.shape[0] and np.isfinite(z[y2, x2]):
                zs.append(zt[y2, x2]); pos.append(s)
        if len(zs) < 15:
            continue
        zs = np.array(zs); pos = np.array(pos)
        axz = zs[np.abs(pos) <= 0.5 * halfw]
        lf = zs[pos < -1.0 * halfw]; rf = zs[pos > 1.0 * halfw]
        if axz.size and lf.size >= 3 and rf.size >= 3:
            diff = float(np.median(axz) - max(np.median(lf), np.median(rf)))
            scores.append(diff)
    if len(scores) < 4:
        return None
    # bank: core SHALLOWER => diff negative on depth-positive z. pit: core deeper => positive.
    frac = float(np.mean([s < -0.3 for s in scores])) if not deeper else float(np.mean([s > 0.3 for s in scores]))
    return frac, len(scores), float(np.median(scores))

def morph_report(z, pred, dx, label):
    ny, nx = z.shape
    out = [f"== {label}"]
    for k, cls in enumerate(['channel', 'pit', 'bank']):
        m = pred[k].astype(bool)
        if not m.any():
            out.append(f"  {cls}: EMPTY"); continue
        lab, n = components(m)
        sizes = sorted([(lab == i).sum() for i in range(1, n+1)], reverse=True)
        main = lab == (np.argmax([(lab == i).sum() for i in range(1, n+1)]) + 1)
        if cls == 'channel':
            r = channel_crossprofile(z, main, dx)
            dtr = dist_in(main)*dx
            wmed = np.median(dtr[dtr > 0])*2 if (dtr > 0).any() else 0
            wp90 = np.percentile(dtr[dtr > 0], 90)*2 if (dtr > 0).any() else 0
            if r is None:
                out.append(f"  {cls}: {m.sum()}c ncomp={n} crossprofile INSUFFICIENT wmed={wmed:.0f}m")
            else:
                frac, ns, meddiff = r
                v = 'PASS' if frac >= 0.6 and wp90/max(wmed,1) <= 2.0 else 'FAIL'
                out.append(f"  {cls}: {v} {m.sum()}c ncomp={n} flank-test frac={frac:.2f} ({ns} sections, axis-flank meddiff={meddiff:+.1f}m) width med={wmed:.0f}m p90={wp90:.0f}m ratio={wp90/max(wmed,1):.2f}")
        else:
            kind = 'ring-shallower' if cls == 'pit' else 'ring-deeper'
            per = []
            for i in range(1, n+1):
                cm_mask = lab == i
                if cm_mask.sum() < 30 or cm_mask.sum() < 0.1 * sizes[0]:
                    continue
                r = closure_test(z, cm_mask, dx, deeper=(cls == 'pit'))
                bc = shell_contrast(z, cm_mask, deeper=(cls == 'pit'))
                if r is not None:
                    per.append((cm_mask.sum(), r[0], r[2], bc[0] if bc else None))
            if not per:
                out.append(f"  {cls}: {m.sum()}c ncomp={n} closure INSUFFICIENT")
            else:
                frac_w = sum(s*f for s, f, _, _ in per) / sum(s for s, _, _, _ in per)
                worst = min(per, key=lambda t: t[1])
                bcs = [(s, b) for s, _, _, b in per if b is not None]
                bfrac = (sum(s*b for s, b in bcs) / sum(s for s, _ in bcs)) if bcs else 0.0
                v = 'PASS' if (frac_w >= 0.75 and worst[1] >= 0.5 and bfrac >= 0.6) else 'FAIL'
                det = " ".join(f"[{s}c:{f:.2f}]" for s, f, _, _ in per[:5])
                det += f" boundary={bfrac:.2f}" 
                # elongated main comp: cross-axis closure is the fair test (axis ends are open by construction)
                xa = ''
                ys2, xs2 = np.where(main)
                pts2 = np.c_[xs2 * dx, ys2 * dx].astype(float)
                pts2c = pts2 - pts2.mean(0)
                cov = pts2c.T @ pts2c / len(pts2c)
                ev = sorted(np.linalg.eigvalsh(cov), reverse=True)
                elong = (ev[0] / max(ev[1], 1e-9)) ** 0.5 if len(ev) == 2 else 1.0
                if elong >= 2.0:
                    r2 = crossaxis_closure(z, main, dx, deeper=(cls == 'pit'))
                    if r2 is not None:
                        v2 = 'PASS' if r2[0] >= 0.6 else 'FAIL'
                        xa = f" | elongated x{elong:.1f} crossaxis={r2[0]:.2f}({r2[1]}sec,med{r2[2]:+.1f})->{v2}"
                        if v2 == 'PASS' and v == 'FAIL':
                            v = 'PASS*'
                out.append(f"  {cls}: {v} {m.sum()}c ncomp={n} closure({kind}) wmean={frac_w:.2f} worst={worst[1]:.2f} {det}{xa}")
    return "\n".join(out)
