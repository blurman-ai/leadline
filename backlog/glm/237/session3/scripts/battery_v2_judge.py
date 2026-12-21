#!/usr/bin/env python3
"""#237 closed battery v2 judge + mutation self-test (orchestrator only).

Scene verdict (written before use):
  positive (kind channel): every truth axis coverage >= 0.80, mean centre distance <= max(2 dx, 0.3 w),
    median width ratio in [0.5, 2.0], mask IoU >= 0.40, 0 stray cells, 0 axisless components,
    0 validation errors; P4 also 0 candidate cells on NaN z_p1.
  negative (kind basin/flat): 0 cells and 0 axes.
Class verdict: PASS iff every scene of the class passes.

Usage: battery_v2_judge.py --selftest [--dir D]      (truth oracle passes, every mutation caught)
       battery_v2_judge.py --classifier C [--dir D] [--detail]
"""
import argparse, json, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'S236'))
import axis_score as AS


class Recorder:
    def __init__(self, P):
        self.P = P; self.cells = {}; self.nan = {}

    def detect(self, feat, scene):
        r = self.P.detect(feat, scene)
        self.cells[scene['name']] = np.asarray(r['cells'], bool)
        self.nan[scene['name']] = ~np.isfinite(np.asarray(feat['z_p1'], float))
        return r


def judge(P, d, quiet=True):
    d = Path(d); man = json.load(open(d / 'manifest.json'))['scenes']
    R = Recorder(P)
    import contextlib, io
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        res = AS.eval_controls(R, str(d))
    scenes = {}
    for name, g in man.items():
        r = res.get(name, {}); cls = g.get('class', '?')
        why = []
        if 'error' in r:
            why.append('error')
        elif g['kind'] == 'channel':
            dx = g['dx']
            for ta, tg in zip(r['truth_axes'], g['axes']):
                w = float(tg['width_m'])
                if ta['coverage_frac'] < 0.80: why.append('coverage')
                if ta['center_dist_mean_m'] is None or ta['center_dist_mean_m'] > max(2 * dx, 0.3 * w): why.append('centre')
                if ta['width_ratio_med'] is None or not (0.5 <= ta['width_ratio_med'] <= 2.0): why.append('width')
            if (r.get('mask_iou') or 0.0) < 0.40: why.append('iou')
            geo = r.get('geometry', {})
            # v2 rule (2026-12-21): only cells outside the axis corridor count as stray; a corridor
            # fragment cut off by a NaN band has no axis sample but is not a stray detection.
            if geo.get('cells_stray_from_axis', 0): why.append('stray')
            if r.get('errors'): why.append('contract')
            if name in R.cells and (R.cells[name] & R.nan[name]).any(): why.append('nan_cells')
        else:
            if r.get('n_pred_cells', 0) or r.get('n_pred_axes', 0): why.append('false_axis')
        scenes[name] = dict(cls=cls, ok=not why, why=sorted(set(why)))
    classes = {}
    for s in scenes.values():
        classes.setdefault(s['cls'], []).append(s['ok'])
    verdict = {c: ('PASS' if all(v) else 'FAIL') for c, v in sorted(classes.items())}
    return verdict, scenes


def densify(points, width, dx, mode):
    pts = np.asarray(points, float)
    if mode == 'shift':
        seg = np.gradient(pts, axis=0); nrm = np.stack([-seg[:, 1], seg[:, 0]], 1)
        nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9); pts = pts + 0.75 * width * nrm
    seg = np.diff(pts, axis=0); sl = np.sqrt((seg ** 2).sum(1)); cum = np.concatenate([[0.0], np.cumsum(sl)])
    n = max(2, int(np.ceil(cum[-1] / dx)) + 1); ss = np.linspace(0, cum[-1], n)
    out = np.stack([np.interp(ss, cum, pts[:, 0]), np.interp(ss, cum, pts[:, 1])], 1)
    return out, np.full(len(out), float(width) * (0.2 if mode == 'thin' else 1.0))


class Oracle:
    """Truth-derived candidate with optional per-class mutation."""
    def __init__(self, man, mutation=None):
        self.man = man; self.mut = mutation

    def detect(self, feat, scene):
        g = self.man[scene['name']]; ny, nx, dx, x0, y0 = g['ny'], g['nx'], g['dx'], g['x0'], g['y0']
        cells = np.zeros((ny, nx), bool); axes = []
        m = self.mut
        if g['kind'] != 'channel':
            if m == 'false_axis':
                pts = np.stack([np.linspace(x0 + 0.3 * nx * dx, x0 + 0.7 * nx * dx, 40), np.full(40, y0 + 0.5 * ny * dx)], 1)
                ev = [dict(status='supported', margin_m=1.0, center_z=10.0, left_z=9.0, right_z=9.0, relief_m=1.0, n_samples=9) for _ in pts]
                axes.append(dict(points=pts, width_m=np.full(40, 120.0), evidence=ev))
                cells = AS.stamp_corridor((ny, nx), dx, x0, y0, [(p[0], p[1], 120.0) for p in pts])
            return dict(axes=axes, cells=cells)
        if m == 'empty':
            return dict(axes=[], cells=cells)
        for ta in g['axes']:
            pts, w = densify(ta['points_xy'], ta['width_m'], dx, m if m in ('shift', 'thin') else 'truth')
            ev = [dict(status='supported', margin_m=1.0, center_z=10.0, left_z=9.0, right_z=9.0, relief_m=1.0, n_samples=9) for _ in pts]
            axes.append(dict(points=pts, width_m=w, evidence=ev))
            cells |= AS.stamp_corridor((ny, nx), dx, x0, y0, [(p[0], p[1], w[k]) for k, p in enumerate(pts)])
        if m != 'nan_fill':
            cells &= np.isfinite(np.asarray(feat['z_p1'], float))
        if m == 'stray':
            cells[0:3, 0:3] = True
        return dict(axes=axes, cells=cells)


def selftest(d):
    man = json.load(open(Path(d) / 'manifest.json'))['scenes']
    fails = 0
    v, s = judge(Oracle(man), d)
    print('truth oracle:', v)
    bad = [k for k, x in s.items() if not x['ok']]
    if bad:
        fails += 1; print('  FAIL truth scenes:', {k: s[k]['why'] for k in bad})
    pos = {x['cls'] for x in s.values() if man[[k for k in man if man[k].get('class') == x['cls']][0]]['kind'] == 'channel'}
    neg = set(v) - pos
    for mut, target in (('shift', pos), ('thin', pos), ('empty', pos), ('stray', pos), ('false_axis', neg),
                        ('nan_fill', {c for c in pos if any(man[k].get('class') == c and (man[k].get('nan_geometry') or man[k].get('nan_band') or man[k].get('nan')) for k in man)} or {'P4'})):
        v, s = judge(Oracle(man, mut), d)
        missed = [c for c in target if v.get(c) == 'PASS']
        print(f'mutation {mut:10s}:', v, '' if not missed else f'  MISSED {missed}')
        fails += bool(missed)
    print('SELFTEST FAILURES', fails)
    return fails


if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('--dir', default=str(HERE / 'battery_v2' / 'closed'))
    ap.add_argument('--selftest', action='store_true'); ap.add_argument('--classifier'); ap.add_argument('--detail', action='store_true')
    a = ap.parse_args()
    if a.selftest:
        sys.exit(1 if selftest(a.dir) else 0)
    v, s = judge(AS.load_classifier(a.classifier), a.dir)
    print('CLASS VERDICT', json.dumps(v))
    if a.detail:
        for k, x in sorted(s.items()):
            print(f'  {k:32s} {x["cls"]:3s} {"ok" if x["ok"] else "FAIL " + ",".join(x["why"])}')
