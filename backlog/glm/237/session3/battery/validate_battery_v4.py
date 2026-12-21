#!/usr/bin/env python3
"""Validate battery_v3/final_blind2 against CLASS_SPEC_237.md checks. Writes VALIDATION.md."""
import json
import math
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
S237 = HERE.parent
S236 = S237.parent / 'S236'
sys.path.insert(0, str(S236))
sys.path.insert(0, str(S237))
sys.path.insert(0, str(HERE))
import make_axis_controls as M       # noqa: E402
import make_battery_v3 as V3         # noqa: E402

SET = None    # bound in main() per validated set


def bilin(z, dx, x, y):
    ny, nx = z.shape
    gx = min(max(x / dx, 0.0), nx - 1.001)
    gy = min(max(y / dx, 0.0), ny - 1.001)
    i0, j0 = int(gx), int(gy)
    tx, ty = gx - i0, gy - j0
    return ((1 - tx) * (1 - ty) * z[j0, i0] + tx * (1 - ty) * z[j0, i0 + 1] +
            (1 - tx) * ty * z[j0 + 1, i0] + tx * ty * z[j0 + 1, i0 + 1])


def read_tsv(path):
    lines = path.read_text().splitlines()
    cols = lines[0].split('\t')
    rows = [ln.split('\t') for ln in lines[1:]]
    return cols, rows


def axis_samples(pts, dx, n=200):
    """Sample points, unit directions along a polyline at ~uniform arc length."""
    pts = np.asarray(pts, float)
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    cum = np.concatenate([[0.0], np.cumsum(seg)])
    out = []
    for f in np.linspace(0.03, 0.97, n):
        s = f * cum[-1]
        i = min(int(np.searchsorted(cum, s, 'right')) - 1, len(pts) - 2)
        t = (s - cum[i]) / seg[i] if seg[i] > 0 else 0.0
        p = pts[i] + t * (pts[i + 1] - pts[i])
        d = pts[i + 1] - pts[i]
        d = d / np.linalg.norm(d)
        out.append((p, d))
    return out


def dist_to_axes(x, y, axes):
    pt = np.array([[x]], float), np.array([[y]], float)
    return min(float(M.seg_dist(pt[0], pt[1], np.asarray(a['points'], float))[0, 0]) for a in axes)


def validate_scene(name, man, p, results):
    cls = man['class']
    nx, ny, dx = man['nx'], man['ny'], man['dx']
    Ww, Hw = nx * dx, ny * dx
    fails = []

    def req(cond, msg):
        if not cond:
            fails.append(msg)

    z, X, Y, info = V3.construct_v3(p)
    base = info['base']

    # chart: contour levels with segments (>= 2; waived to >= 1 for P5 and N2 no-isobath
    # scenes per CLASS_SPEC_237 "Variation and counts"), >= 1 sounding
    waived = cls == 'P5' or (cls == 'N2' and p.get('no_isobath'))
    c = M.parse_chart(str(SET / man['chart']))
    nlev = sum(1 for lvl, segs in c['contours'] if len(segs) > 0)
    req(nlev >= (1 if waived else 2), f'chart has {nlev} non-empty contour levels')
    req(len(c['soundings']) >= 1, 'chart has no soundings')
    if waived:
        sx, sy, ox, oy = c['scaleX'], c['scaleY'], c['ox'], c['oy']
        cpts = []
        for lvl, segs in c['contours']:
            for ax_, ay_, bx_, by_ in segs:
                p0 = np.array([ox + ax_ / sx, oy + ay_ / sy])
                p1 = np.array([ox + bx_ / sx, oy + by_ / sy])
                for f in (0.0, 0.5, 1.0):
                    cpts.append(p0 + f * (p1 - p0))
        if cls == 'P5':
            # no contour segment within 2 widths of any axis
            if cpts:
                carr = np.array(cpts)
                for am in man['axes']:
                    d = M.seg_dist(carr[:, 0], carr[:, 1], np.asarray(am['points_xy'], float))
                    req(float(d.min()) > 2.0 * am['width_m'] - 1e-6,
                        f'contour within 2 widths of the axis (min d {float(d.min()):.1f})')
            # soundings present near the axis (normal density)
            near = 0
            for gx, gy, _d in c['soundings']:
                wx, wy = ox + gx / sx, oy + gy / sy
                if any(float(M.seg_dist(np.array([wx]), np.array([wy]),
                                        np.asarray(am['points_xy'], float))[0])
                       <= 2.0 * am['width_m'] for am in man['axes']):
                    near += 1
            req(near >= 2, f'only {near} soundings within 2 widths of the axis')
        if cls == 'N2' and p.get('no_isobath') and cpts:
            # no contour segment inside the pit support
            supp = info['support']
            for q in cpts:
                i, j = int(round(q[0] / dx)), int(round(q[1] / dx))
                if 0 <= i < nx and 0 <= j < ny:
                    req(not supp[j, i], 'contour segment inside the pit support')

    # TSV loads with grid size
    cols, rows = read_tsv(SET / man['tsv'])
    req(len(rows) == nx * ny, f'TSV rows {len(rows)} != nx*ny {nx * ny}')
    ix, iy, iz = cols.index('x'), cols.index('y'), cols.index('z_p1')

    # truth mask file
    tm = np.load(SET / man['truth_mask'])
    req(tm.shape == (ny, nx), 'truth mask shape mismatch')

    if cls.startswith('P'):
        axes = info['axes']
        req(bool(tm.any()), 'truth mask empty')
        req(np.array_equal(tm, info['mask']), 'truth mask differs from reconstruction')
        # axes inside grid, length >= 6 x width (manifest/stored polylines)
        for am in man['axes']:
            pts = np.asarray(am['points_xy'], float)
            w = am['width_m']
            req(pts[:, 0].min() >= -1e-6 and pts[:, 0].max() <= Ww + 1e-6
                and pts[:, 1].min() >= -1e-6 and pts[:, 1].max() <= Hw + 1e-6,
                'axis outside grid')
            seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
            req(float(seg.sum()) >= 6.0 * w - 1e-6, 'length < 6 x width')
        # floor deeper than both banks along the axis
        for ai, a in enumerate(axes):
            w = a['width_m']
            off = 0.5 * w + max(2 * dx, 0.2 * w)
            for pnt, d in axis_samples(a['points'], dx):
                if not (0.0 <= pnt[0] <= (nx - 1) * dx and 0.0 <= pnt[1] <= (ny - 1) * dx):
                    continue        # extension past the border (exit-open scenes)
                nvec = np.array([-d[1], d[0]])
                zf = bilin(z, dx, pnt[0], pnt[1])
                for sgn in (-1.0, 1.0):
                    q = pnt + sgn * off * nvec
                    if not (0 <= q[0] <= (nx - 1) * dx and 0 <= q[1] <= (ny - 1) * dx):
                        continue
                    # confluence: bank point inside another axis' channel is not a bank
                    other = [b for bi, b in enumerate(axes) if bi != ai]
                    if other and dist_to_axes(q[0], q[1], other) <= 0.6 * max(
                            b['width_m'] for b in other):
                        continue
                    zb = bilin(z, dx, q[0], q[1])
                    req(zf > zb, f'floor not deeper than bank at ({pnt[0]:.0f},{pnt[1]:.0f})')
        # open at least at one end of the main axis (strengthened rule, orchestrator audit):
        # the end is within 2 dx of the grid border, or the analytic depth sampled along the
        # axis direction from the end to 2 widths beyond never drops below
        # (floor depth at the end - 0.25 x relief); a ray that leaves the grid before 2 widths
        # with no drop counts as open (the channel leaves the scene).
        a0m = man['axes'][0]
        pts_m = np.asarray(a0m['points_xy'], float)
        w0 = a0m['width_m']
        rel0 = axes[0]['relief']
        Wg, Hg = (nx - 1) * dx, (ny - 1) * dx
        open_end = False
        for end, outward in ((pts_m[0], pts_m[0] - pts_m[1]), (pts_m[-1], pts_m[-1] - pts_m[-2])):
            outward = outward / np.linalg.norm(outward)
            if min(end[0], Wg - end[0], end[1], Hg - end[1]) <= 2 * dx:
                open_end = True
                break
            floor_end = bilin(z, dx, end[0], end[1])
            ok = True
            step = max(dx / 2.0, 1.0)
            t = 0.0
            while t <= 2 * w0 + 1e-9:
                q = end + outward * t
                if not (0.0 <= q[0] <= Wg and 0.0 <= q[1] <= Hg):
                    break       # leaves the scene with no drop so far: open
                if bilin(z, dx, q[0], q[1]) < floor_end - 0.25 * rel0 - 1e-9:
                    ok = False
                    break
                t += step
            if ok:
                open_end = True
                break
        req(open_end, 'channel not open at either end (depth drops below floor - 0.25 relief)')
        if cls == 'P2':
            sx, sy, ox, oy = c['scaleX'], c['scaleY'], c['ox'], c['oy']
            for gx, gy, _d in c['soundings']:
                wx, wy = ox + gx / sx, oy + gy / sy
                dmin = min(float(M.seg_dist(np.array([wx]), np.array([wy]),
                                            np.asarray(a['points'], float))[0])
                           - 2.0 * a['width_m'] for a in axes)
                req(dmin >= -1e-6, f'sounding within 2 widths of axis at ({wx:.0f},{wy:.0f})')
        if cls == 'P4':
            nb = man['nan_band']
            ang = math.radians(nb['normal_deg'])
            nvec = (math.cos(ang), math.sin(ang))
            half = nb['width_m'] / 2.0
            p0 = nb['p0']
            fvals = []
            for pnt, _d in axis_samples(axes[0]['points'], dx, n=400):
                fvals.append((pnt[0] - p0[0]) * nvec[0] + (pnt[1] - p0[1]) * nvec[1])
            fvals = np.array(fvals)
            req(bool((np.abs(fvals) <= half).any()), 'NaN band does not cross the truth axis')
            req(bool((fvals > half).any()) and bool((fvals < -half).any()),
                'NaN band does not fully cross the channel (no axis on both sides)')
            nan_rows = [r for r in rows if r[iz].strip().lower() == 'nan']
            req(len(nan_rows) > 0, 'no NaN cells in z_p1')
            w = axes[0]['width_m']
            near = [r for r in nan_rows
                    if dist_to_axes(float(r[ix]), float(r[iy]), [axes[0]]) <= 0.6 * w]
            req(len(near) > 0, 'NaN band cells do not cover the channel body')
    else:
        req(not bool(tm.any()), 'negative truth mask not empty')
        if cls in ('N2', 'N3'):
            sup = info['support']
            req(not (sup[0, :].any() or sup[-1, :].any() or sup[:, 0].any()
                     or sup[:, -1].any()), 'feature touches grid border (not closed)')
        if cls == 'N4':
            anom = info['anom']
            R = p['D'] / 2.0
            relief = p['relief']
            centers = p['centers']
            for i in range(len(centers) - 1):
                c1, c2 = np.array(centers[i]), np.array(centers[i + 1])
                mid = 0.5 * (c1 + c2)
                rim = bilin(anom, dx, mid[0], mid[1])
                floors = []
                for cc in (c1, c2):
                    near = (np.abs(X - cc[0]) <= 0.4 * R) & (np.abs(Y - cc[1]) <= 0.4 * R)
                    floors.append(float(anom[near].max()) if near.any()
                                  else bilin(anom, dx, cc[0], cc[1]))
                req(min(floors) - rim >= 0.30 * relief - 1e-9,
                    f'rim between pits {i},{i + 1} less than 30 % relief below floors')
    results.append((name, cls, fails))


CHECKS_TEXT = ('Checks: chart has >= 2 contour levels and soundings (waived to >= 1 level for P5 '
               'and N2 no-isobath scenes per the spec); TSV loads with the manifest '
               'grid size; positives: non-empty truth mask, axis inside grid, analytic floor '
               'deeper than both banks along the axis, OPEN at >= 1 end (end within 2 dx of the '
               'grid border, or depth along the axis direction to 2 widths beyond never drops '
               'below floor-at-end - 0.25 x relief), length >= 6 x width, '
               'P2 no sounding within 2 widths of the axis, P4 NaN band in z_p1 crossing the '
               'truth axis, P5 no contour segment within 2 widths of the axis and >= 2 '
               'soundings near the axis; negatives: empty truth mask, N2/N3 closed (off the '
               'grid border), N2 no-isobath scene has no contour segment inside the pit '
               'support, N4 rims between pits >= 30 % of relief shallower than the floors.')


def validate_set(set_name):
    global SET
    SET = HERE / set_name
    man = json.load(open(SET / 'manifest.json'))['scenes']
    params = json.load(open(SET / 'params.json'))
    results = []
    for name, m in man.items():
        validate_scene(name, m, params[name], results)
        status = 'PASS' if not results[-1][2] else 'FAIL'
        print(f'{status} {name} ({m["class"]})')
        for f in results[-1][2][:5]:
            print('   -', f)
    return results


def section(title, results, note=None, result_word=True):
    lines = [f'## {title}', '']
    if note:
        lines += [note, '']
    lines += ['| scene | class | result |', '| --- | --- | --- |']
    for name, cls, fails in results:
        if result_word:
            lines.append(f'| {name} | {cls} | {"PASS" if not fails else "FAIL"} |')
        else:
            lines.append(f'| {name} | {cls} | legacy |')
    nfail = sum(1 for _, _, f in results if f)
    if result_word:
        lines += ['', f'Result: {len(results) - nfail}/{len(results)} PASS.', '']
    else:
        lines += ['', f'{len(results)} scenes listed from the manifest (not revalidated).', '']
    return lines, nfail


def main():
    sets = sys.argv[1:] or ['closed_v4', 'final_blind4']
    all_results = [(s, validate_set(s)) for s in sets]
    nfail = sum(1 for _, res in all_results for _, _, f in res if f)
    doc = HERE / 'VALIDATION.md'
    # keep the earlier sections (final_blind2 legacy, closed_v3, final_blind3) as written
    KEEP = ('final_blind2 (legacy, untouched)', 'closed_v3', 'final_blind3')
    kept = {}
    if doc.exists():
        cur = None
        for ln in doc.read_text().splitlines():
            if ln.startswith('## '):
                cur = ln[3:].strip()
                kept[cur] = [ln]
            elif cur is not None:
                kept[cur].append(ln)
    lines = ['# battery_v3 validation', '', CHECKS_TEXT, '']
    for title in KEEP:
        if title in kept:
            body = kept[title]
            while body and not body[-1].strip():
                body.pop()
            lines += body + ['']
    for set_name, results in all_results:
        sec, _f = section(set_name, results)
        lines += sec
    doc.write_text('\n'.join(lines))
    print('updated VALIDATION.md;', nfail, 'failures')
    return 1 if nfail else 0


if __name__ == '__main__':
    sys.exit(main())
