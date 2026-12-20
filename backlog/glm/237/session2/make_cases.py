#!/usr/bin/env python3
"""Export #236 deep0 reference axes for the #237 named cases into S237/f21_src/cases.json."""
import json, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'S236')); import axis_score as AS
TUNE = ROOT / 'F20/F18/rA'
P = AS.load_classifier(str(ROOT / 'S236/candidate_rA/axis_prototype_deep0.py'))
man = json.load(open(TUNE / 'tune/manifest.json'))['charts']
LABEL = {('ru5ntl01', 1): ('ru5ntl01_axis1_artifact', 'TIN artifact: no soundings/isobaths in the wedge; must be rejected'),
         ('ru5ntl01', 9): ('ru5ntl01_axis9_real_1p6m', 'real small waterway, soundings along it; keep'),
         ('ru5ntl01', 18): ('ru5ntl01_axis18_fairwy1698', 'FAIRWY 1698 Korabelnyy Channel 4.3-5.7 m; keep'),
         ('ru5ntl01', 21): ('ru5ntl01_axis21_shallow_wide', 'shallow wide trough, partly observed; report'),
         ('us5balad', 0): ('us5balad_axis0_drgare', 'DRGARE channel; keep')}
for k in range(1, 12):
    LABEL[('us5balad', k)] = (f'us5balad_axis{k}_shallow', 'weak shallow contour-following low (3 and 5 named by author); decide by stated rule, report margin')
out = []
for key in ('ru5ntl01', 'us5balad'):
    g = man[key]
    _, _, r, *_ = AS.run_chart(P, str(TUNE / g['chart']), str(TUNE / g['tsv']), dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=key))
    for ai, a in enumerate(r['axes']):
        if (key, ai) not in LABEL:
            continue
        ev = a['evidence']
        out.append(dict(chart=key, name=LABEL[(key, ai)][0], label=LABEL[(key, ai)][1], points=np.asarray(a['points'], float).tolist(), width_m=np.asarray(a['width_m'], float).tolist(),
                        ref_center_z=float(np.median([e['center_z'] for e in ev if e.get('center_z') is not None])),
                        ref_margin=float(np.median([e['margin_m'] for e in ev if e.get('margin_m') is not None]))))
json.dump(out, open(HERE / 'f21_src/cases.json', 'w'))
print(len(out), [c['name'] for c in out])
