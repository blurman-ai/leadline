#!/usr/bin/env bash
# Q3 corpus runner, one lane. Usage: corpus.sh TAG PCG_ITERS [bench flags...]
# Runs every pair of the 17-pair corpus (corpus/tune.txt + corpus/holdout.txt) with the hidden-isobath bench
# and the truth-isobath records, LL_DIAG=1 (true PCG residual of both solves).
# Records diag/q3/<TAG>__<pair>.rec.tsv (hidden isobath) and .iso.tsv (truth isobaths); logs runs/q3/.
cd "$(git rev-parse --show-toplevel)" || exit 2
TAG=$1; ITERS=$2; shift 2
export LL_DIAG=1
for pair in $(cat corpus/tune.txt corpus/holdout.txt | grep -v '^#'); do
  c=${pair%%__*}; t=${pair##*__}
  bash backlog/glm/hinge_study/run_capped.sh -m 4096 -t 1500 -n "q3/${TAG}__${pair}" -- \
    ./build/release/crossband_bench --coarse "data-local/crossband_typed/${c}.chart" \
    --truth "data-local/crossband_typed/${t}.chart" --variant "${LL_VARIANT:-canonical}" --densify-max-depth 0 --holdout 0 \
    --holdout-records "diag/q3/${TAG}__${pair}.rec.tsv" --iso-records "diag/q3/${TAG}__${pair}.iso.tsv" \
    --tension-pcg "$ITERS" "$@"
  echo "${TAG}__${pair} rc=$? $(grep -E '^DIAG pcg' "backlog/glm/hinge_study/runs/q3/${TAG}__${pair}.log" | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')$(grep '^TIME wall=' "backlog/glm/hinge_study/runs/q3/${TAG}__${pair}.log")" \
    >> "diag/q3/${TAG}.status"
done
echo "END ${TAG} $(date +%H:%M:%S)" >> "diag/q3/${TAG}.status"
