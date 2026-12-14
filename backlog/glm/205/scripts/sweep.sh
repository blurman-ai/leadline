#!/usr/bin/env bash
# #205 corpus sweep, one variant. Usage: sweep.sh <pairs-file> <TAG> [bench flags...]
# One bench run per pair: holdout solve (auto hidden rung), whole-chart per-sample records, one plot at the
# pair's frozen crop centre (scripts/centers.txt). Raw output: data-local/205/<TAG>/.
# Deterministic: same chart + same flags -> same records (ref_sample_hash is printed for the check).
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
PAIRS=$1; TAG=$2; shift 2
D=data-local/crossband_typed_194
OUT=data-local/205/$TAG
mkdir -p "$OUT"
export LL_DIAG=1
while read -r pair; do
  case "$pair" in ''|'#'*) continue ;; esac
  c=${pair%%__*}; t=${pair##*__}
  read -r cx cy < <(awk -v k="$c" '$1==k {print $2, $3}' backlog/glm/205/centers.txt)
  pc=()
  if [ -n "${cx:-}" ] && [ -n "${cy:-}" ]; then pc=(--plot-center "$cx" "$cy"); fi
  start=$(date +%s)
  ./build/release/crossband_bench --coarse "$D/$c.chart" --truth "$D/$t.chart" \
    --variant "${LL_VARIANT:-tension}" --holdout 0 --densify-max-depth 0 --sample-step 25 \
    --tension-pcg "${PCG:-2500}" \
    --holdout-records "$OUT/${TAG}__${pair}.rec.tsv" \
    --holdout-plot "$OUT/${TAG}__${pair}.plot" \
    "${pc[@]}" "$@" > "$OUT/${TAG}__${pair}.log" 2>&1
  rc=$?
  echo "${TAG}__${pair} rc=${rc} wall=$(( $(date +%s) - start ))s $*" >> "$OUT/status.txt"
done < "$PAIRS"
echo "END $TAG" >> "$OUT/status.txt"
