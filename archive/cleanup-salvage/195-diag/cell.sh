#!/usr/bin/env bash
# usage: cell.sh NAME PAIR [ENV=VAL ...] -- bench flags
set -uo pipefail
cd "$(dirname "$0")/.."
name=$1; pair=$2; shift 2
envs=()
while [ "$#" -gt 0 ] && [ "$1" != "--" ]; do envs+=("$1"); shift; done
shift
c=${pair%__*}; t=${pair#*__}; D=data-local/crossband_typed
log=diag/runs/$name.log
( ulimit -v $((6000*1024)); env LL_DIAG=1 "${envs[@]}" setarch -R /usr/bin/time -f "TIME wall=%e rss=%M" timeout 1800 \
  ./build/release/crossband_bench --coarse $D/$c.chart --truth $D/$t.chart --variant canonical \
  --densify-max-depth 0 --holdout 0 "$@" ) >diag/runs/$name.out 2>$log
rc=$?
recon=$(grep -o "recon_br_mean=[0-9.]*" $log | cut -d= -f2)
rmse=$(grep "^XB snd n=" $log | grep -o " rmse=[0-9.]*" | cut -d= -f2)
pcg=$(grep "DIAG pcg" $log | awk "{for(i=1;i<=NF;i++) if(\$i ~ /^rN\/b=/) printf \"%s;\", substr(\$i,6)}")
pw=$(grep "DIAG effPower" $log | awk "{printf \"%s;\", substr(\$2,10)}")
aud=$(grep "DIAG final audit" $log | tail -1 | sed "s/.*nonP1_vs_trueP1=//")
echo "$name rc=$rc recon=$recon rmse=$rmse pow=$pw pcgrel=$pcg audit=$aud"
