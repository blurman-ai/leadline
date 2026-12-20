#!/bin/bash
# run candidates on the #237 limit controls; print scorer lines + nan-strip cell count
cd "$(dirname "$0")/.."
for spec in "final:S236/candidate_rA/axis_prototype_final.py:" "deep0:S236/candidate_rA/axis_prototype_deep0.py:" "R1:S237/axis_prototype_237.py:" "R1nosig:S237/axis_prototype_237.py:LEADLINE_R1_NOSIG=1" ${EXTRA}; do
  IFS=: read tag cand envv <<< "$spec"
  echo "## $tag"
  env $envv python3 S236/axis_score.py --classifier $cand --mode controls --controls S237/limit_controls --tag ${tag}_limits --out S237/orch 2>&1 | grep -E "dx10 "
  env $envv python3 - "$cand" <<'PY'
import sys, json, numpy as np
sys.path.insert(0, 'S236'); import axis_score as AS
d = 'S237/limit_controls/'; g = json.load(open(d + 'manifest.json'))['scenes']['nan_strip_dx10']
P = AS.load_classifier(sys.argv[1])
f, s, r, e, w, t = AS.run_chart(P, d + g['chart'], d + g['tsv'], dict(dx=g['dx'], x0=0.0, y0=0.0, name='nan'))
b = g['nan_box']; X = np.arange(g['nx']) * 10.0
cols = (X >= b[0]) & (X <= b[1])
print('   nan_strip cells inside NaN strip:', int(r['cells'][:, cols].sum()), 'statuses', {k: sum(1 for a in r['axes'] for e in a['evidence'] if e['status'] == k) for k in ('supported', 'weak', 'absent', 'insufficient')})
PY
done
