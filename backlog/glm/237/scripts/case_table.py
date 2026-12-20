#!/usr/bin/env python3
"""#237 named-case table: each deep0 axis (reference) on a chart vs candidate axes/cells.

For every reference axis: centre depth, median margin, and per candidate the fraction of reference
points with a candidate cell (coverage) and the candidate section statuses/sources nearest to them.
"""
import json, sys, os
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'S236')); import axis_score as AS
TUNE = ROOT / 'F20' / 'F18' / 'rA'
REF = ROOT / 'S236/candidate_rA/axis_prototype_deep0.py'


def run(cand, key, env=None):
    old = dict(os.environ); os.environ.update(env or {})
    try:
        P = AS.load_classifier(str(cand)); g = json.load(open(TUNE / 'tune/manifest.json'))['charts'][key]
        return AS.run_chart(P, str(TUNE / g['chart']), str(TUNE / g['tsv']), dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=key)), g
    finally:
        os.environ.clear(); os.environ.update(old)


def main(key, cands):
    (f, s, ref, *_), g = run(REF, key)
    dx, x0, y0 = g['dx'], g['x0'], g['y0']
    res = {}
    for name, path, env in cands:
        (_, _, r, *_), _ = run(path, key, env); res[name] = r
    print(f'== {key}: reference deep0 axes {len(ref["axes"])}')
    hdr = f'{"ax":>3} {"len":>5} {"w":>4} {"cz":>5} {"mrg":>5}' + ''.join(f' | {n:>8} cov  near-status' for n, _, _ in cands)
    print(hdr)
    for ai, a in enumerate(ref['axes']):
        p = np.asarray(a['points']); ev = a['evidence']
        cz = np.median([e['center_z'] for e in ev if e.get('center_z') is not None])
        mg = np.median([e['margin_m'] for e in ev if e.get('margin_m') is not None])
        L = np.hypot(*np.diff(p, axis=0).T).sum()
        row = f'{ai:3d} {L:5.0f} {np.median(a["width_m"]):4.0f} {cz:5.2f} {mg:5.2f}'
        ii = np.clip(np.rint((p[:, 0] - x0) / dx).astype(int), 0, g['nx'] - 1); jj = np.clip(np.rint((p[:, 1] - y0) / dx).astype(int), 0, g['ny'] - 1)
        for name, _, _ in cands:
            r = res[name]; cov = r['cells'][jj, ii].mean()
            cnt = {}
            if r['axes']:
                Q = np.concatenate([np.asarray(b['points']) for b in r['axes']]); E = [e for b in r['axes'] for e in b['evidence']]
                for k in range(0, len(p), 2):
                    d = np.hypot(*(Q - p[k]).T); m = int(np.argmin(d))
                    if d[m] <= max(2 * dx, 0.25 * a['width_m'][k]):
                        e = E[m]; lab = e['status'][:3] + ('/' + e.get('source', '')[:3] if e['status'] == 'supported' else '')
                        if e['status'] == 'insufficient' and e.get('margin_m') is not None: lab = 'unc'
                    else:
                        lab = '-'
                    cnt[lab] = cnt.get(lab, 0) + 1
            row += f' | {cov:8.2f}  ' + ','.join(f'{k}:{v}' for k, v in sorted(cnt.items(), key=lambda t: -t[1])[:4])
        print(row)


if __name__ == '__main__':
    C = [('final', ROOT / 'S236/candidate_rA/axis_prototype_final.py', None),
         ('R1', HERE / 'axis_prototype_237.py', {'LEADLINE_ZOC_A': '1.0', 'LEADLINE_ZOC_B': '0.02'}),
         ('R2', HERE / 'axis_prototype_237.py', None)]
    for key in sys.argv[1:]:
        main(key, C)
