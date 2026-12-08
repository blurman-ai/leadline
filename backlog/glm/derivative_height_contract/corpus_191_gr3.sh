#!/usr/bin/env bash
# #191 focused GR3CFQQK probe: naive, canonical, geometry-only insertion, and tension with/without
# the new closed-contour derivative term. Resumable; JOBS/CAP_MB/FORCE control execution.
set -uo pipefail
cd "$(dirname "$0")/../../.."
BIN=./build/release/crossband_bench
D=data/enc/crossband
OUT=backlog/glm/derivative_height_contract/corpus191
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
PAIRS_FILE=backlog/glm/derivative_height_contract/pairs_gr3.txt
CAP_MB=${CAP_MB:-6000}
JOBS=${JOBS:-3}
mkdir -p "$OUT"
[ -x "$BIN" ] || { echo "missing $BIN" >&2; exit 2; }

variant_flags() {
  case $1 in
    naive) echo "--variant naive" ;;
    canonical) echo "--variant canonical" ;;
    coarseonly) echo "--variant canonical --sched-coarse-only" ;;
    tensiongeom) echo "--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0 --tension-closed-contour 0" ;;
    tension) echo "--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0" ;;
    *) return 1 ;;
  esac
}

capped_cell() {
  local log=$1
  shift
  ulimit -v $((CAP_MB * 1024)) 2>/dev/null
  /usr/bin/time -f "TIME wall=%e rss=%M" timeout 3600 "$BIN" "$@" >"$log.out" 2>"$log"
}

run_cell() {
  local pair=$1 variant=$2
  local coarse=${pair%__*} truth=${pair#*__}
  local log="$OUT/$pair.$variant.txt" records="$OUT/$pair.$variant.records.tsv" plot="$OUT/$pair.$variant.plot"
  if [ -z "${FORCE:-}" ] && [ -f "$log" ] && grep -q '^TIME wall=' "$log"; then
    echo "SKIP $pair $variant (done)"
    return 0
  fi
  echo "RUN  $pair $variant $(date +%H:%M:%S)"
  # shellcheck disable=SC2046
  if ( capped_cell "$log" --coarse "$D/$coarse.chart" --truth "$D/$truth.chart" $(variant_flags "$variant") \
       --densify-max-depth 0 --holdout 0 --records "$records" --holdout-plot "$plot" ); then
    rm -f "$log.out"
    gzip -f "$records" "$plot"
    echo "OK   $pair $variant $(grep '^TIME' "$log")"
  else
    echo "FAIL $pair $variant status=$? $(date +%H:%M:%S)" | tee "$log.status"
  fi
}

TASKS=()
while IFS= read -r pair; do
  [ -z "$pair" ] && continue
  TASKS+=("$pair naive" "$pair canonical" "$pair coarseonly" "$pair tensiongeom" "$pair tension")
done < "$PAIRS_FILE"
worker() {
  local i
  for ((i = WORKER; i < ${#TASKS[@]}; i += JOBS)); do
    # shellcheck disable=SC2086
    run_cell ${TASKS[$i]}
  done
}

echo "== start $(date +%H:%M:%S) cells=${#TASKS[@]} jobs=$JOBS cap_mb=$CAP_MB"
for ((w = 0; w < JOBS; ++w)); do
  WORKER=$w worker &
done
wait
VARIANTS=naive,canonical,coarseonly,tensiongeom,tension
python3 "$SUM" --pairs "$PAIRS_FILE" --variants "$VARIANTS" "$OUT" > "$OUT/summary_gr3.md"
python3 "$SUM" --tsv --pairs "$PAIRS_FILE" --variants "$VARIANTS" "$OUT" > "$OUT/summary_gr3.tsv"
echo "== done $(date +%H:%M:%S): $(ls "$OUT" 2>/dev/null | grep -c '\.status$') failed"
