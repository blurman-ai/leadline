#!/usr/bin/env bash
# #205 blind-rule runner: apply one rule of scripts/rules.py to every pair of a pairs file.
# Usage: apply_rules.sh <pairs-file> <R1|R2|R3> [TAG]
# The rule's operands come from features.tsv (chart-derived: strip width, sounding spacing, mesh median
# edge of a base solve). No deviation, truth cell or hidden-isobath geometry enters the rule.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
PAIRS=$1; RULE=$2; TAG=${3:-$RULE}
D=data-local/crossband_typed_194
OUT=data-local/205/$TAG
mkdir -p "$OUT"
export LL_DIAG=1
while read -r pair; do
  case "$pair" in ''|'#'*) continue ;; esac
  c=${pair%%__*}; t=${pair##*__}
  read -r cx cy < <(awk -v k="$c" '$1==k {print $2, $3}' backlog/glm/205/centers.txt)
  flags=$(python3 backlog/glm/205/scripts/rules.py "$RULE" | awk -v k="$c" '$1==k {$1="";$2="";sub(/^  */,"");print}')
  pc=()
  if [ -n "${cx:-}" ] && [ -n "${cy:-}" ]; then pc=(--plot-center "$cx" "$cy"); fi
  start=$(date +%s)
  # shellcheck disable=SC2086
  ./build/release/crossband_bench --coarse "$D/$c.chart" --truth "$D/$t.chart" \
    --variant tension --holdout 0 --densify-max-depth 0 --sample-step 25 --tension-pcg 2500 \
    --holdout-records "$OUT/${TAG}__${pair}.rec.tsv" --holdout-plot "$OUT/${TAG}__${pair}.plot" \
    "${pc[@]}" $flags > "$OUT/${TAG}__${pair}.log" 2>&1
  echo "${TAG}__${pair} rc=$? wall=$(( $(date +%s) - start ))s rule=${RULE}: ${flags}" >> "$OUT/status.txt"
done < "$PAIRS"
echo "END $TAG" >> "$OUT/status.txt"
