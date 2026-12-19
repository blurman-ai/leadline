#!/usr/bin/env bash
# #228 blind #161 hold-out gate: mode 0 reference vs mode 12 candidate on the frozen #167 hold-out.
# Mirrors backlog/glm/tension_gate/corpus_170.sh (same bench, flags, plot centres, summarizer),
# adding only --sched-placement-law 0 vs 12 on --variant canonical.
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 1
BIN=./build/release/crossband_bench
DATA=${DATA:-/home/localadm/projects/leadline/data-local/crossband_typed_194}
OUT=${OUT:-backlog/glm/228/holdout_mode12}
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
PAIRS_FILE=corpus/holdout.txt
CENTERS=${CENTERS:-backlog/glm/tension_gate/plot_centers.tsv}
CAP_MB=${CAP_MB:-6000}
JOBS=${JOBS:-3}
mkdir -p "$OUT"
[ -x "$BIN" ] || { echo "missing $BIN" >&2; exit 2; }

mapfile -t PAIRS < <(sed -e 's/[[:space:]]*$//' -e '/^#/d' -e '/^$/d' "$PAIRS_FILE")
SELECTED=()
for pair in "${PAIRS[@]}"; do
  if [ -z "${ONLY:-}" ] || [[ ",$ONLY," == *",$pair,"* ]]; then
    SELECTED+=("$pair")
  fi
done

variant_flags() {
  case $1 in
    naive) echo "--variant naive" ;;
    mode0) echo "--variant canonical --sched-placement-law 0" ;;
    mode12) echo "--variant canonical --sched-placement-law 12" ;;
    *) return 1 ;;
  esac
}

plot_center_args() {
  awk -F '\t' -v pair="$1" '$1==pair {print "--plot-center " $2 " " $3; found=1} END {exit found?0:1}' "$CENTERS" 2>/dev/null || true
}

capped_cell() {
  local log=$1
  shift
  ulimit -v $((CAP_MB * 1024)) 2>/dev/null
  local now
  now=$(ulimit -v)
  if [ "$now" = "unlimited" ] || [ "$now" -gt $((CAP_MB * 1024)) ]; then
    echo "REFUSE: memory cap not applied (limit=$now)" >&2
    return 97
  fi
  /usr/bin/time -f "TIME wall=%e rss=%M" timeout 3600 "$BIN" "$@" >"$log.out" 2>"$log"
}

run_cell() {
  local pair=$1 variant=$2
  local coarse=${pair%__*} truth=${pair#*__}
  local log="$OUT/$pair.$variant.txt" records="$OUT/$pair.$variant.records.tsv" plot="$OUT/$pair.$variant.plot"
  if [ -z "${FORCE:-}" ]; then
    if [ -f "$log" ] && grep -q '^TIME wall=' "$log"; then echo "SKIP $pair $variant (done)"; return 0; fi
    if [ -f "$log.status" ]; then echo "SKIP $pair $variant (failed earlier: $(cat "$log.status"))"; return 0; fi
  fi
  echo "RUN  $pair $variant $(date +%H:%M:%S)"
  # shellcheck disable=SC2046
  if ( capped_cell "$log" --coarse "$DATA/$coarse.chart" --truth "$DATA/$truth.chart" $(variant_flags "$variant") \
       --densify-max-depth 0 --holdout 0 --records "$records" --holdout-plot "$plot" $(plot_center_args "$pair") ); then
    rm -f "$log.out"
    gzip -f "$records" "$plot"
    echo "OK   $pair $variant $(grep '^TIME' "$log")"
  else
    echo "FAIL $pair $variant status=$? $(date +%H:%M:%S)" | tee "$log.status"
  fi
}

TASKS=()
for pair in "${SELECTED[@]}"; do
  TASKS+=("$pair naive" "$pair mode0" "$pair mode12")
done
worker() {
  local i
  for ((i = WORKER; i < ${#TASKS[@]}; i += JOBS)); do
    # shellcheck disable=SC2086
    run_cell ${TASKS[$i]}
  done
}

echo "== start $(date +%H:%M:%S) pairs=${#SELECTED[@]} cells=${#TASKS[@]} jobs=$JOBS cap_mb=$CAP_MB"
for ((w = 0; w < JOBS; ++w)); do
  WORKER=$w worker &
done
wait

VARIANTS=naive,mode0,mode12
python3 "$SUM" --pairs "$PAIRS_FILE" --variants "$VARIANTS" "$OUT" > "$OUT/summary_holdout.md"
python3 "$SUM" --tsv --pairs "$PAIRS_FILE" --variants "$VARIANTS" "$OUT" > "$OUT/summary_holdout.tsv"
failed=$(find "$OUT" -maxdepth 1 -name '*.status' 2>/dev/null | wc -l)
echo "== done $(date +%H:%M:%S): $failed failed"
