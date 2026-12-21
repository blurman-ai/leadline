#!/bin/bash
# Orchestrator verification of an executor snapshot. Usage: verify_candidate.sh <candidate.py> <tag>
set -u
cd "$(dirname "$0")/.."
C="$1"; T="$2"; O=S237/orch; mkdir -p $O S237/cand
cp "$C" S237/cand/axis_prototype_$T.py; C=S237/cand/axis_prototype_$T.py
echo "== $T sha256 $(sha256sum $C | cut -c1-16)"
echo "-- source audit (forbidden tokens)"
grep -nE "DRGARE|FAIRWY|DEPARE|d_wall|d_land|WALL|LAND|truth|manifest|\.npy|heldout|S236|S237|ru5ntl01|us5balad|au439145|rcid|percentile|quantile" $C | grep -vE "^\s*[0-9]+:\s*#" | head -30
python3 S236/axis_score.py --classifier $C --mode tune --tag ${T}_tune --out $O > $O/${T}_tune.log 2>&1 &
python3 S236/axis_score.py --classifier $C --mode controls --controls F21/axis_controls_open_os --tag ${T}_open --out $O > $O/${T}_open.log 2>&1 &
python3 S236/axis_score.py --classifier $C --mode controls --controls S237/limit_controls_os --tag ${T}_limits --out $O > $O/${T}_limits.log 2>&1 &
python3 S236/axis_score.py --classifier $C --mode controls --controls S236/closed_controls_os --tag ${T}_closed --out $O > $O/${T}_closed.log 2>&1 &
python3 S236/axis_score.py --classifier $C --mode controls --controls S237/closed2_os --tag ${T}_closed2 --out $O > $O/${T}_closed2.log 2>&1 &
(cd F21 && python3 case_eval.py --classifier ../$C) > $O/${T}_cases.log 2>&1 &
python3 - "$C" > $O/${T}_nan.log 2>&1 <<'PY' &
import sys, json, numpy as np
sys.path.insert(0, 'S236'); import axis_score as AS
P = AS.load_classifier(sys.argv[1])
for d, name in (('S237/limit_controls_os/', 'nan_strip_dx10'), ('S237/closed2_os/', 'c2_nanstrip_dx15')):
    g = json.load(open(d + 'manifest.json'))['scenes'][name]
    f, s, r, e, w, t = AS.run_chart(P, d + g['chart'], d + g['tsv'], dict(dx=g['dx'], x0=0.0, y0=0.0, name=name))
    nanm = ~np.isfinite(f['z_p1'])
    print(name, 'cells on NaN strip', int((r['cells'] & nanm).sum()), 'of', int(nanm.sum()))
PY
wait
for f in tune open limits closed closed2; do echo "-- $f"; grep -E "POOLED|nCh=|^[a-z_0-9]+ +(channel|basin|flat) |ERROR|Traceback" $O/${T}_$f.log; done
grep -E "2281" $O/${T}_tune.log
echo "-- cases"; grep -E "FAIRWY|axis1_|axis9_|axis18|axis21|axis[0-9]+_shallow|axis0_" $O/${T}_cases.log | sed -E 's/\[[^]]*\]//'
echo "-- nan"; cat $O/${T}_nan.log
