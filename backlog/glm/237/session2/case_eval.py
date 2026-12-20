#!/usr/bin/env python3
"""#237 named-case check (open). Reference axes (cases.json) are #236 deep0 axes on RU5NTL01 and
US5BALAD, with the author's case labels. For a candidate it reports, per reference axis, the
fraction of reference points covered by candidate cells and the status/source of the nearest
candidate section; plus FAIRWY 1698/1697 recall. Usage:
  python3 case_eval.py --classifier axis_prototype.py
"""
import argparse, json, os, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import axis_eval as AS
TUNE = HERE / 'F18' / 'rA'


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--classifier', default=str(HERE / 'axis_prototype.py')); a = ap.parse_args()
    cases = json.load(open(HERE / 'cases.json'))
    man = json.load(open(TUNE / 'tune/manifest.json'))['charts']
    P = AS.load_classifier(a.classifier)
    out = {}
    for key in sorted({c['chart'] for c in cases}):
        g = man[key]
        feat, scene, r, errs, warns, dt = AS.run_chart(P, str(TUNE / g['chart']), str(TUNE / g['tsv']), dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=key))
        dx, x0, y0 = g['dx'], g['x0'], g['y0']
        cells = r['cells']
        print(f'== {key}: axes {len(r["axes"])} cells {int(cells.sum())} errors {len(errs)}')
        for f in g['features']:
            if f['kind'] == 'FAIRWY' and f['label'] == 'tune':
                m = np.load(os.path.join(TUNE, g['truth_dir'], f['mask'])).astype(bool)
                rec = float((cells & m).sum() / max(1, m.sum()))
                print(f'   FAIRWY {f["rcid"]} recall {rec:.2f}'); out[f'{key}_FAIRWY_{f["rcid"]}_recall'] = rec
        Q = np.concatenate([np.asarray(b['points']) for b in r['axes']]) if r['axes'] else np.zeros((0, 2))
        E = [e for b in r['axes'] for e in b['evidence']]
        for c in cases:
            if c['chart'] != key:
                continue
            p = np.asarray(c['points']); w = np.asarray(c['width_m'])
            ii = np.clip(np.rint((p[:, 0] - x0) / dx).astype(int), 0, g['nx'] - 1); jj = np.clip(np.rint((p[:, 1] - y0) / dx).astype(int), 0, g['ny'] - 1)
            cov = float(cells[jj, ii].mean())
            cnt = {}; mg = []
            for k in range(len(p)):
                lab = '-'
                if len(Q):
                    d = np.hypot(*(Q - p[k]).T); m = int(np.argmin(d))
                    if d[m] <= max(2 * dx, 0.25 * w[k]):
                        e = E[m]; lab = e['status'] + ('/' + str(e.get('source')) if e.get('source') else '')
                        if e.get('margin_m') is not None: mg.append(e['margin_m'])
                cnt[lab] = cnt.get(lab, 0) + 1
            print(f'   {c["name"]:<28} [{c["label"]}] ref cz {c["ref_center_z"]:.2f} ref margin {c["ref_margin"]:.2f} | coverage {cov:.2f} | cand margin med {np.median(mg) if mg else float("nan"):.2f} | ' + ', '.join(f'{k}:{v}' for k, v in sorted(cnt.items(), key=lambda t: -t[1])))
            out[c['name']] = dict(coverage=cov, statuses=cnt, cand_margin_med=(float(np.median(mg)) if mg else None))
    json.dump(out, open(HERE / ('case_eval_' + Path(a.classifier).stem + '.json'), 'w'), indent=1)


if __name__ == '__main__':
    main()
