#!/bin/bash
# Orchestrator scoring of one executor candidate. Usage: score_round.sh <candidate.py> <tag>
set -u
cd "$(dirname "$0")/.."
C="$1"; T="$2"; O=S237/orch
bash S237/verify_candidate.sh "$C" "$T" > $O/${T}_verify.log 2>&1
grep -A30 "source audit" $O/${T}_verify.log | sed -n 2,6p | grep -v "^--" | sed "s/^/AUDIT /"
grep -E "POOLED" $O/${T}_tune.log | sed -E "s/.*(P=[^ ]+ R=[^ ]+).*CORRECTED.*(R=[^ ]+).*(noLabelDRGARE=[^ ]+).*/TUNE \1 corr\2 \3/"
grep -E "2281" $O/${T}_tune.log | sed "s/^/AU /"
grep -E "FAIRWY|axis1_|axis9_|axis8_|axis9_shallow" $O/${T}_cases.log | sed -E "s/\[[^]]*\]//; s/\|.*cand/ cand/" | sed "s/^/CASE /"
cat $O/${T}_nan.log | sed "s/^/NAN /"
for s in open limits closed closed2; do grep -E "^[a-z0-9_]+ +(channel|basin|flat) " $O/${T}_$s.log | awk -v s=$s "{print \"SET\", s, \$1, \$2, \$3, \$4, \$5, \$6, \$7}"; done
for s in limit_controls3 limit_controls4 limit_controls5; do python3 S236/axis_score.py --classifier $C --mode controls --controls F21/$s --tag ${T}_$s --out $O 2>&1 | grep -E "^o[345]_" | awk -v s=$s "{print \"SET\", s, \$1, \$2, \$3, \$4, \$5, \$6, \$7, \$9}"; done
python3 S237/battery_v2_judge.py --classifier $C --detail 2>&1 | grep -E "VERDICT|FAIL" | sed "s/^/V2 /"
