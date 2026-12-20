#!/usr/bin/env python3
"""#237 diag: per-axis source evidence for a candidate (default deep0) on tune charts + controls."""
import json, sys, os
from pathlib import Path
from multiprocessing import Pool
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(HERE)); sys.path.insert(0, str(ROOT / 'S236'))
import axis_score as AS
import src_evidence as SE
TUNE = ROOT / 'F20' / 'F18' / 'rA'
CAND = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / 'S236/candidate_rA/axis_prototype_deep0.py')


def jobs():
    man = json.load(open(TUNE / 'tune/manifest.json'))['charts']
    for k, g in man.items():
        yield ('tune', k, str(TUNE / g['chart']), str(TUNE / g['tsv']), g, str(TUNE / g['truth_dir']))
    for cdir in (ROOT / 'F20/axis_controls_open', ROOT / 'S236/closed_controls'):
        m = json.load(open(cdir / 'manifest.json'))['scenes']
        for k, g in m.items():
            yield ('ctrl', k, str(cdir / g['chart']), str(cdir / g['tsv']), g, None)


def run(job):
    kind, key, chart, tsv, g, tdir = job
    P = AS.load_classifier(CAND)
    feat, scene, out, errs, warns, dt = AS.run_chart(P, chart, tsv, dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=key))
    ny, nx = feat['z_p1'].shape; dx = g['dx']; x0 = g['x0']; y0 = g['y0']
    tu = np.zeros((ny, nx), bool); nl = np.zeros((ny, nx), bool)
    if tdir:
        for f in g['features']:
            m = np.load(os.path.join(tdir, f['mask'])).astype(bool)
            (tu if f['label'] == 'tune' else nl)[...] |= m
    src = SE.load_sources(chart)
    rows = []
    for ai, a in enumerate(out['axes'] if out else []):
        pts = np.asarray(a['points'], float); w = np.asarray(a['width_m'], float); ev = a['evidence']
        n = len(pts)
        tg = np.gradient(pts, axis=0); tg /= np.maximum(np.hypot(tg[:, 0], tg[:, 1]), 1e-12)[:, None]
        cen = np.zeros(n, int); sideL = np.zeros(n, bool); sideR = np.zeros(n, bool); brk = np.zeros(n, bool)
        anyiso = np.zeros(n, bool); cdep = np.full(n, np.nan)
        ins = np.zeros(n, bool); inl = np.zeros(n, bool)
        sup = np.array([e['status'] in ('supported', 'weak') for e in ev])
        for k in range(n):
            p = pts[k]; t = tg[k]; nv = np.array([-t[1], t[0]]); wk = w[k]
            aw = max(0.5 * wk, 2 * dx)
            ss, uu, dd = SE.box_soundings(src, p, t, nv, 1.5 * wk, aw)
            c = np.abs(ss) <= 0.5 * wk
            cen[k] = int(c.sum())
            if c.any(): cdep[k] = float(np.median(dd[c]))
            cz = ev[k].get('center_z')
            sL = (ss < -0.5 * wk); sR = (ss > 0.5 * wk)
            cs, cl = SE.line_crossings(src, p, nv, 1.5 * wk)
            anyiso[k] = len(cs) > 0
            if cz is not None:
                sideL[k] = bool((sL & (dd < cz)).any() or ((cs < 0) & (cl < cz)).any())
                sideR[k] = bool((sR & (dd < cz)).any() or ((cs > 0) & (cl < cz)).any())
                lv = set(cl[(cs < 0) & (cl < cz)].tolist()) & set(cl[(cs > 0) & (cl < cz)].tolist())
                brk[k] = len(lv) > 0
            ii = int(np.clip(round((p[0] - x0) / dx), 0, nx - 1)); jj = int(np.clip(round((p[1] - y0) / dx), 0, ny - 1))
            ins[k] = tu[jj, ii]; inl[k] = nl[jj, ii]
        czs = [e['center_z'] for e in ev if e.get('center_z') is not None]
        mg = [e['margin_m'] for e in ev if e.get('margin_m') is not None]
        L = float(np.hypot(*np.diff(pts, axis=0).T).sum())
        rows.append(dict(kind=kind, key=key, axis=ai, n=n, len=L, w=float(np.median(w)),
                         cz=float(np.median(czs)) if czs else None, margin=float(np.median(mg)) if mg else None,
                         sup=float(sup.mean()), cen_obs=float((cen > 0)[sup].mean()) if sup.any() else 0,
                         both_banks=float((sideL & sideR)[sup].mean()) if sup.any() else 0,
                         bracket=float(brk[sup].mean()) if sup.any() else 0,
                         obs_or_brk=float(((cen > 0) | brk)[sup].mean()) if sup.any() else 0,
                         anyiso=float(anyiso[sup].mean()) if sup.any() else 0,
                         inside=float(ins.mean()), in_nl=float(inl.mean()),
                         cdep_minus_cz=float(np.nanmedian(cdep - np.array([e.get('center_z') if e.get('center_z') is not None else np.nan for e in ev]))) if np.isfinite(cdep).any() else None))
    return key, rows, int(out['cells'].sum()) if out else 0


if __name__ == '__main__':
    with Pool(12) as pool:
        res = pool.map(run, list(jobs()))
    allrows = []
    print(f"{'key':>20} {'ax':>3} {'len':>5} {'w':>5} {'cz':>6} {'mrg':>5} {'sup':>4} {'cen':>4} {'bnk':>4} {'brk':>4} {'o|b':>4} {'iso':>4} {'in':>4} {'nl':>4} {'dsz':>5}")
    for key, rows, nc in res:
        for r in rows:
            allrows.append(r)
            f = lambda v, fmt: (fmt % v) if v is not None else '  -'
            print(f"{key:>20} {r['axis']:3d} {r['len']:5.0f} {r['w']:5.0f} {f(r['cz'],'%6.2f')} {f(r['margin'],'%5.2f')} {r['sup']:4.2f} {r['cen_obs']:4.2f} {r['both_banks']:4.2f} {r['bracket']:4.2f} {r['obs_or_brk']:4.2f} {r['anyiso']:4.2f} {r['inside']:4.2f} {r['in_nl']:4.2f} {f(r['cdep_minus_cz'],'%5.2f')}")
    json.dump(allrows, open(HERE / ('diag_axes_' + Path(CAND).stem + '.json'), 'w'), indent=1)
