#!/usr/bin/env python3
"""#237 diag: per-axis status/source breakdown inside vs outside tune control for a candidate."""
import json, sys, os
from pathlib import Path
from multiprocessing import Pool
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'S236'))
import axis_score as AS
TUNE = ROOT / 'F20' / 'F18' / 'rA'
CAND = sys.argv[1]; KEYS = sys.argv[2].split(',')


def run(key):
    man = json.load(open(TUNE / 'tune/manifest.json'))['charts']; g = man[key]
    P = AS.load_classifier(CAND)
    feat, scene, out, errs, warns, dt = AS.run_chart(P, str(TUNE / g['chart']), str(TUNE / g['tsv']), dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=key))
    ny, nx = feat['z_p1'].shape; dx, x0, y0 = g['dx'], g['x0'], g['y0']
    tu = np.zeros((ny, nx), bool)
    for f in g['features']:
        if f['label'] == 'tune':
            tu |= np.load(os.path.join(TUNE, g['truth_dir'], f['mask'])).astype(bool)
    lines = [f'== {key} axes {len(out["axes"])} cells {int(out["cells"].sum())}']
    tot = {}
    for ai, a in enumerate(out['axes']):
        pts = np.asarray(a['points']); ev = a['evidence']
        ii = np.clip(np.rint((pts[:, 0] - x0) / dx).astype(int), 0, nx - 1); jj = np.clip(np.rint((pts[:, 1] - y0) / dx).astype(int), 0, ny - 1)
        ins = tu[jj, ii]
        cnt = {}
        for k, e in enumerate(ev):
            lab = e['status'] + ('/' + e.get('source', '?') if e['status'] in ('supported', 'weak') else ('/unc' if e.get('unconstrained') else ('/unc-weak' if e['status'] == 'insufficient' and e.get('margin_m') is not None else '')))
            kk = ('IN ' if ins[k] else 'out') + ' ' + lab
            cnt[kk] = cnt.get(kk, 0) + 1; tot[kk] = tot.get(kk, 0) + 1
        mg = [e['margin_m'] for e in ev if e.get('margin_m') is not None]
        cz = [e['center_z'] for e in ev if e.get('center_z') is not None]
        lines.append(f'  ax{ai} n={len(ev)} in={ins.mean():.2f} cz={np.median(cz):.1f} mg={np.median(mg):.2f} ' + ' '.join(f'{k}:{v}' for k, v in sorted(cnt.items())))
    lines.append('  TOTAL ' + ' '.join(f'{k}:{v}' for k, v in sorted(tot.items())))
    return '\n'.join(lines)


if __name__ == '__main__':
    with Pool(len(KEYS)) as p:
        for s in p.map(run, KEYS):
            print(s)
