#!/usr/bin/env python3
"""Validation for the #237 battery_v2 (closed + final_blind). Writes VALIDATION.md.

Reconstructs every analytic scene from params.json via make_battery_v2.construct and checks the
on-disk chart/TSV/mask/manifest against CLASS_SPEC_237.md and the battery assignment:
  - every chart: >= 2 contour levels with segments, >= 1 sounding; >= 2 levels cut the feature band
  - every TSV: loads, grid size and coordinates match the manifest
  - positives: truth mask non-empty; truth axis inside the grid; analytic floor deeper than both
    banks along the axis (sampled, junction zones excluded); P2: no sounding within 2 widths of any
    axis; P4: NaN band present in z_p1 and crossing the truth axis, channel cells outside the band
    are not NaN
  - negatives: empty truth mask; N2/N3/N4 feature support clear of the grid border;
    N4 rims between adjacent pits shallower than floors by >= 30 % of relief
  - no two scenes share parameters
"""
import json
import math
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_battery_v2 as B  # noqa: E402
M = B.M

FAILURES = []


def check(cond, scene, msg):
    if not cond:
        FAILURES.append(f'{scene}: {msg}')
    return bool(cond)


def load_tsv(path):
    lines = open(path).read().splitlines()
    cols = lines[0].split('\t')
    arr = np.array([[float(v) for v in ln.split('\t')] for ln in lines[1:]])
    return cols, arr


def chart_items(chart_path):
    c = M.parse_chart(str(chart_path))
    levels = {float(lv): len(segs) for lv, segs in c['contours']}
    snd = [(c['ox'] + gx / c['scaleX'], c['oy'] + gy / c['scaleY'], float(d))
           for gx, gy, d in c['soundings']]
    return levels, snd


def nearest_z(z, dx, x, y):
    i = int(round(x / dx))
    j = int(round(y / dx))
    i = min(max(i, 0), z.shape[1] - 1)
    j = min(max(j, 0), z.shape[0] - 1)
    return float(z[j, i]), i, j


def bank_ok_near_junction(p, off, nvec, axes, self_i, dx):
    for k, a in enumerate(axes):
        if k == self_i:
            continue
        bx = np.array([[p[0] + nvec[0] * off, p[0] - nvec[0] * off]])
        by = np.array([[p[1] + nvec[1] * off, p[1] - nvec[1] * off]])
        d = M.seg_dist(bx, by, a['points'])[0]
        if np.any(d <= a['support'] + dx):
            return True
    return False


def validate_positive(name, p, info, z, dx, entry):
    nx, ny = p['nx'], p['ny']
    cls = p['class']
    mask = info['mask']
    check(mask.any(), name, 'truth mask empty for a positive class')
    # spec parameter ranges
    for ai, a in enumerate(p['axes']):
        if cls == 'P3':
            check(50.0 <= a['width_m'] <= 120.0, name, f'axis {ai}: P3 width out of 50..120')
            check(1.2 <= a['relief'] <= 2.0, name, f'axis {ai}: P3 relief out of 1.2..2.0')
        else:
            check(80.0 <= a['width_m'] <= 250.0, name, f'axis {ai}: width out of 80..250')
            check(3.0 <= a['relief'] <= 10.0, name, f'axis {ai}: relief out of 3..10')
    if cls == 'P3':
        bed = float(z[mask].max())
        check(bed <= 3.0, name, f'P3 bed depth {bed:.2f} m > 3 m')
    if cls == 'P4':
        nb = p['nan_band']
        check(50.0 <= nb['width_m'] <= 150.0, name, 'P4 band width out of 50..150')
        check(40.0 <= nb['crossing_deg'] <= 90.0, name, 'P4 crossing angle out of 40..90')
    saved = np.load(HERE / entry['set'] / entry['truth_mask'])
    check(saved.shape == (ny, nx) and np.array_equal(saved, mask), name, 'saved mask != analytic mask')
    Wx, Hy = (nx - 1) * dx, (ny - 1) * dx
    axes = info['axes']
    for ai, a in enumerate(axes):
        pts = a['points']
        check(np.all(pts[:, 0] >= 0) and np.all(pts[:, 0] <= Wx)
              and np.all(pts[:, 1] >= 0) and np.all(pts[:, 1] <= Hy),
              name, f'axis {ai} leaves the grid')
        # floor deeper than both banks along the axis (sampled; skip junction zones)
        n_s, valid = 60, 0
        for s in np.linspace(0.05, 0.95, n_s):
            pnt, th = B.point_at_frac(pts, float(s))
            nvec = (-math.sin(th), math.cos(th))
            off = 0.5 * a['width_m'] + max(1.5 * dx, 0.15 * a['width_m'])
            if bank_ok_near_junction(pnt, off, nvec, axes, ai, dx):
                continue
            if not (0 <= pnt[0] + nvec[0] * off <= Wx and 0 <= pnt[1] + nvec[1] * off <= Hy):
                continue
            if not (0 <= pnt[0] - nvec[0] * off <= Wx and 0 <= pnt[1] - nvec[1] * off <= Hy):
                continue
            valid += 1
            f_z, _, _ = nearest_z(z, dx, *pnt)
            b1, _, _ = nearest_z(z, dx, pnt[0] + nvec[0] * off, pnt[1] + nvec[1] * off)
            b2, _, _ = nearest_z(z, dx, pnt[0] - nvec[0] * off, pnt[1] - nvec[1] * off)
            check(f_z > b1 and f_z > b2, name,
                  f'axis {ai} floor not deeper than banks at s={s:.2f} ({f_z:.2f} vs {b1:.2f}/{b2:.2f})')
        check(valid >= 20, name, f'axis {ai}: only {valid} clean bank samples')
    # length >= 6 x width per axis
    for ai, a in enumerate(axes):
        check(B.polyline_len(a['points']) >= 6.0 * a['width_m'] * 0.999, name,
              f'axis {ai}: length < 6 x width')


def validate_set(set_name, per_class_expected):
    sdir = HERE / set_name
    man = json.load(open(sdir / 'manifest.json'))
    params = json.load(open(sdir / 'params.json'))
    scenes = man['scenes']
    per_class = {}
    for name, entry in scenes.items():
        cls = entry['class']
        per_class[cls] = per_class.get(cls, 0) + 1
        p = params[name]
        entry['set'] = set_name
        nx, ny, dx = entry['nx'], entry['ny'], entry['dx']
        check(entry['kind'] in ('channel', 'basin', 'flat'), name, 'bad kind')
        check(entry['name'] == name and p['class'] == cls, name, 'name/class mismatch')
        check(10.0 <= dx <= 20.0 and 120 <= nx <= 200 and 120 <= ny <= 200,
              name, f'grid out of spec range (nx={nx} ny={ny} dx={dx})')
        check(3 <= p['snd_step'] <= 8, name, 'sounding step out of 3..8')
        z, X, Y, info = B.construct(p)
        levels, snd = chart_items(sdir / entry['chart'])
        # chart content
        n_lev = sum(1 for v in levels.values() if v > 0)
        check(n_lev >= 2, name, f'chart has {n_lev} contour levels with segments')
        check(len(snd) >= 1, name, 'chart has no soundings')
        lo, hi = info['band']
        n_cut = sum(1 for lv, cnt in levels.items() if cnt > 0 and lo < lv < hi)
        check(n_cut >= 2, name, f'only {n_cut} contour levels cut the feature band ({lo:.2f}..{hi:.2f})')
        # TSV grid
        cols, arr = load_tsv(sdir / entry['tsv'])
        ix, iy, iz = cols.index('x'), cols.index('y'), cols.index('z_p1')
        check(arr.shape[0] == nx * ny, name, f'TSV rows {arr.shape[0]} != nx*ny {nx*ny}')
        ux = np.unique(arr[:, ix])
        uy = np.unique(arr[:, iy])
        check(len(ux) == nx and abs(ux[0] - entry['x0']) < 1e-6 and abs(ux[-1] - (entry['x0'] + (nx - 1) * dx)) < 1e-6,
              name, 'TSV x coordinates != manifest grid')
        check(len(uy) == ny and abs(uy[0] - entry['y0']) < 1e-6 and abs(uy[-1] - (entry['y0'] + (ny - 1) * dx)) < 1e-6,
              name, 'TSV y coordinates != manifest grid')
        zp = arr[:, iz].reshape(ny, nx)
        if cls.startswith('P'):
            validate_positive(name, p, info, z, dx, entry)
            if cls == 'P2':
                for (sxw, syw, _d) in snd:
                    pt = np.array([[sxw], [syw]], float)
                    for a in info['axes']:
                        d = M.seg_dist(pt, pt, a['points'])[0, 0]
                        check(d > 2.0 * a['width_m'], name,
                              f'sounding at ({sxw:.0f},{syw:.0f}) within 2 widths of the axis')
                check(len(snd) >= 10, name, 'P2 chart lost too many soundings')
            if cls == 'P4':
                nb = entry['nan_band']
                ang = math.radians(nb['normal_deg'])
                nvec = (math.cos(ang), math.sin(ang))
                half = nb['width_m'] / 2.0
                px, py = X, Y
                band = np.abs((px - nb['p0'][0]) * nvec[0] + (py - nb['p0'][1]) * nvec[1]) <= half
                nan_cells = np.isnan(zp)
                check(nan_cells.sum() >= 50, name, f'only {nan_cells.sum()} NaN cells in z_p1')
                check(np.array_equal(nan_cells, band), name, 'NaN cells != declared band')
                check(band.any(axis=0).any() and (band & info['mask']).sum() > 0,
                      name, 'NaN band does not cross the truth mask/axis')
                _, bi, bj = nearest_z(z, dx, *nb['p0'])
                check(np.isnan(zp[bj, bi]), name, 'axis point inside the band is not NaN in z_p1')
                for s in (0.08, 0.92):
                    pnt, _ = B.point_at_frac(info['axes'][0]['points'], s)
                    _, ci, cj = nearest_z(z, dx, *pnt)
                    inside = info['mask'][cj, ci]
                    check((not inside) or (not np.isnan(zp[cj, ci])), name,
                          f'channel cell at s={s} is NaN: channel not findable outside the band')
        else:
            check(not info['mask'].any(), name, 'truth mask non-empty for a negative class')
            saved = np.load(sdir / entry['truth_mask'])
            check(not saved.any() and saved.shape == (ny, nx), name, 'saved negative mask bad')
            if cls in ('N2', 'N3', 'N4'):
                sup = info['support']
                check(not sup[0, :].any() and not sup[-1, :].any()
                      and not sup[:, 0].any() and not sup[:, -1].any(),
                      name, 'closed feature touches the grid border')
            if cls == 'N2':
                check(1.0 <= p['ratio'] <= 10.0 and 3.0 <= p['relief'] <= 8.0,
                      name, 'N2 aspect/relief out of spec')
                fmask = info['feat']
                zf = z[fmask]
                check(float(zf.max() - zf.min()) >= 0.3 * p['relief'] or p['f0'] > 0,
                      name, 'N2 floor not flat-ish')
            if cls == 'N3':
                check(3.0 <= p['ratio'] <= 10.0, name, 'N3 aspect out of spec')
            if cls == 'N4':
                k = len(p['centers'])
                check(3 <= k <= 6 and 150.0 <= p['D'] <= 350.0
                      and 1.1 <= p['spacing_factor'] <= 1.7, name, 'N4 counts/size/spacing out of spec')
                rel = p['relief']
                for i in range(k):
                    for j in range(i + 1, k):
                        dist = math.dist(p['centers'][i], p['centers'][j])
                        if j == i + 1:
                            check(1.1 * p['D'] * 0.999 <= dist <= 1.7 * p['D'] * 1.02,
                                  name, f'adjacent pit spacing {dist:.0f} outside 1.1..1.7 D')
                        else:
                            check(dist > 1.7 * p['D'], name, 'non-adjacent pits too close')
                for i in range(k - 1):
                    c0 = np.array(p['centers'][i])
                    c1 = np.array(p['centers'][i + 1])
                    floor = max(nearest_z(z, dx, *c0)[0], nearest_z(z, dx, *c1)[0])
                    rim = min(nearest_z(z, dx, *(c0 + t * (c1 - c0)))[0]
                              for t in np.linspace(0.15, 0.85, 60))
                    check(floor - rim >= 0.3 * rel, name,
                          f'rim between pits {i},{i+1} only {floor-rim:.2f} m above floor (< 30 % of {rel:.1f})')
        check(np.isfinite(z).all(), name, 'analytic grid has non-finite values')
    for cls in B.CLASSES:
        check(per_class.get(cls, 0) >= per_class_expected, set_name,
              f'class {cls}: {per_class.get(cls, 0)} scenes < {per_class_expected}')
    return man, params


def main():
    closed_man, closed_params = validate_set('closed', 3)
    blind_man, blind_params = validate_set('final_blind', 2)
    sigs = {}
    for tag, prm in (('closed', closed_params), ('blind', blind_params)):
        for name, p in prm.items():
            sig = json.dumps(p, sort_keys=True, default=float)
            check(sig not in sigs, name, f'shares parameters with {sigs.get(sig)}')
            sigs[sig] = name

    # ---- VALIDATION.md
    out = ['# battery_v2 validation (#237)', '',
           'Generator: `make_battery_v2.py` (seed 23701 closed, 23702 final_blind); '
           'validator: `validate_battery_v2.py`. All checks reconstruct the analytic scene from '
           '`params.json` and inspect the on-disk chart, TSV, truth mask and manifest.', '']
    checks = [
        'chart: >= 2 contour levels with segments, >= 1 sounding, >= 2 levels cut the feature band',
        'TSV: loads, row count == nx*ny, x/y coordinates == manifest grid',
        'positives (P1-P4): truth mask non-empty and equal to the analytic mask; every truth axis '
        'inside the grid and length >= 6 x width; analytic floor deeper than both banks at >= 20 '
        'clean samples along each axis (junction zones excluded)',
        'spec parameter ranges: P1/P2/P4 width 80-250 m, relief 3-10 m; P3 width 50-120 m, '
        'relief 1.2-2.0 m, bed depth <= 3 m; P4 band width 50-150 m, crossing 40-90 deg',
        'P2: no sounding within 2 widths of any axis; >= 10 soundings remain on the chart',
        'P4: NaN cells in z_p1 == declared band, band crosses the truth axis/mask, channel cells '
        'near both axis ends outside the band are not NaN',
        'negatives (N1-N4): truth mask empty; N2/N3/N4 feature support clear of the grid border',
        'N4: 3-6 pits, diameter 150-350 m, adjacent spacing 1.1-1.7 D, rim between adjacent pits '
        'shallower than floors by >= 30 % of relief',
        'grid ranges: dx 10-20 m, 120-200 cells per side, sounding step 3-8 cells',
        'no two scenes (within or across sets) share parameters',
    ]
    out += ['## Checks', ''] + [f'- {c}' for c in checks] + ['']
    if FAILURES:
        out += ['## Result: FAIL', '', f'{len(FAILURES)} failures:', '']
        out += [f'- {f}' for f in FAILURES] + ['']
    else:
        n_c = len(closed_man['scenes'])
        n_b = len(blind_man['scenes'])
        out += ['## Result: PASS', '',
                f'All {n_c + n_b} scenes ({n_c} closed, {n_b} final_blind) pass every check.', '']

    def fmt_axis(a):
        return (f'w={a["width_m"]} rel={a["relief"]} hb={a["hb"]} sl={a["sl"]} '
                f'npts={len(a["points"])}')

    out += ['## Closed set scenes', '']
    for name in closed_man['scenes']:
        e = closed_man['scenes'][name]
        p = closed_params[name]
        g = f'grid {p["nx"]}x{p["ny"]}, dx {p["dx"]} g, snd_step {p["snd_step"]}, base0 {p["base0"]}'
        if p['class'].startswith('P'):
            d = (f'{p["class"]} ({p["shape"]}): {g}; axes: ' + ' | '.join(fmt_axis(a) for a in p['axes'])
                 + f'; end_basin amp={p["end_basin"]["amp"]} sigma={p["end_basin"]["sigma"]}'
                 f' at ({p["end_basin"]["cx"]},{p["end_basin"]["cy"]})')
            if p['class'] == 'P4':
                nb = p['nan_band']
                d += (f'; NaN band w={nb["width_m"]} crossing={nb["crossing_deg"]}deg '
                      f'normal={nb["normal_deg"]}deg p0=({nb["p0"][0]},{nb["p0"][1]})')
        elif p['class'] == 'N1':
            d = f'N1 ({p["variant"]}): {g}'
            if 'basin' in p:
                b = p['basin']
                d += f'; basin amp={b["amp"]} rx={b["rx"]} ry={b["ry"]} at ({b["cx"]},{b["cy"]})'
        elif p['class'] == 'N2':
            d = (f'N2: {g}; pit a={p["a"]} ratio={p["ratio"]} theta={p["theta_deg"]} '
                 f'relief={p["relief"]} f0={p["f0"]} at ({p["cx"]},{p["cy"]})')
        elif p['class'] == 'N3':
            d = (f'N3: {g}; depression rx={p["rx"]} ratio={p["ratio"]} theta={p["theta_deg"]} '
                 f'relief={p["relief"]} at ({p["cx"]},{p["cy"]})')
        else:
            d = (f'N4: {g}; {len(p["centers"])} pits D={p["D"]} spacing={p["spacing_factor"]}xD '
                 f'relief={p["relief"]} arc={p["arc_frac"]} centers={p["centers"]}')
        out.append(f'- `{name}` — {d}')
    out += ['', '## Final blind set (names and classes only)', '']
    for name in blind_man['scenes']:
        out.append(f'- `{name}` — {blind_man["scenes"][name]["class"]}')
    out.append('')
    (HERE / 'VALIDATION.md').write_text('\n'.join(out))
    print('FAILURES:', len(FAILURES))
    for f in FAILURES[:40]:
        print(' -', f)
    print('wrote VALIDATION.md')


if __name__ == '__main__':
    main()
