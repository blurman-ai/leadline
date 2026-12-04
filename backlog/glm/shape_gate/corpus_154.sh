#!/usr/bin/env bash
# #154 corpus: the two-axis re-score of the insertion variants on the same 15 Band 3/4 -> Band 5 pairs
# as #152/#153. Axis 1 (OBJECTIVE) is surface shape: the hidden-isobath hold-out bench (a charted rung
# is removed from the coarse chart, the variant surface is rebuilt on the thinned chart, and the
# hidden rung is reconstructed through it and compared in world metres), the isobath-eye stats of the
# absent-level isobath, and the flat-face census. Axis 2 (GUARD) is the Band-5 SOUNDG RMSE, kept as a
# catastrophe tripwire only, reported stratified to insertion-affected vs untouched samples.
#
# Variants (budget 1024, the #153 corpus' setting):
#   naive       — no insertion (both axes' baseline)
#   sched       — scheduler defaults: ear guard on, link factor 1.0, both sources
#   coarseonly  — P1 coarse-face source alone: the control for the Lawson flips of 1024 insertions
#   earsonly    — flat-ear source alone (every height change rides on this source)
#   strip       — the strip path taking flat ears in census order at the SAME budget
#   guardoff    — scheduler with the ear sounding-guard disabled (--sched-guard 1.0)
#
# Every cell runs with --holdout 0 (the chart's longest drawn interior rung) and --records, so the summarizer joins
# variants sample by sample. PHASES="1 2" limits the run; ONLY=pair[,pair] restricts the pairs;
# JOBS=N sets parallel workers (default 3). Resumable: a cell whose log ends in the "TIME wall=" line
# is skipped; a cell with a .status file failed and is not retried (FORCE=1 retries it).
set -uo pipefail
cd "$(dirname "$0")/../../.."
BIN=./build_rel/crossband_bench
D=data/enc/crossband
OUT=backlog/glm/shape_gate/corpus154
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
CAP_MB=${CAP_MB:-6000}
JOBS=${JOBS:-3}
mkdir -p "$OUT"
if [ ! -x "$BIN" ]; then
  echo "missing $BIN — build it: cmake --build build_rel --target crossband_bench -j2" >&2
  exit 2
fi

ALL_PAIRS=(
  JP34NC8G__JP54NC8H JP34NC8G__JP54NC8J
  GR3CFQQK__GR5QQK01 GR3CFQQK__GR5QQK08
  GR4APP12__GR5V6K02 GR4APP12__GR5V6K03
  NO3B1208__NO5D1211 NO3B1208__NO5D1311 NO3B1208__NO5E1209
  AU439145__AU5CPT01 AU439145__AU5HAS01 AU439145__AU5HIN01
  US3EC08M__US5BALAD US3EC08M__US5BALAE US3EC08M__US5BALAF
)
PAIRS=()
for pair in "${ALL_PAIRS[@]}"; do
  if [ -z "${ONLY:-}" ] || [[ ",$ONLY," == *",$pair,"* ]]; then
    PAIRS+=("$pair")
  fi
done

# variant -> crossband flags (all share --holdout/--records below)
variant_flags() {
  case $1 in
    naive) echo "--variant naive" ;;
    sched) echo "--variant sched" ;;
    coarseonly) echo "--variant sched --sched-coarse-only" ;;
    earsonly) echo "--variant sched --sched-ears-only" ;;
    guardoff) echo "--variant sched --sched-guard 1.0" ;;
    strip) echo "--variant refine --strip-ears-shallow --depare-clamp --strip-budget 1024" ;;
    *) return 1 ;;
  esac
}

# Runs one bench cell under the memory cap. A failed ulimit must never mean "uncapped".
capped_cell() {
  local log=$1 cap_mb=$2
  shift 2
  ulimit -v $((cap_mb * 1024)) 2>/dev/null
  local now
  now=$(ulimit -v)
  if [ "$now" = "unlimited" ] || [ "$now" -gt $((cap_mb * 1024)) ]; then
    echo "REFUSE: memory cap not applied (limit=$now)" >&2
    return 97
  fi
  /usr/bin/time -f "TIME wall=%e rss=%M" timeout 3600 "$BIN" "$@" >"$log.out" 2>"$log"
}

run_cell() {
  local pair=$1 variant=$2
  shift 2
  local coarse=${pair%__*} truth=${pair#*__}
  local log="$OUT/$pair.$variant.txt"
  local records="$OUT/$pair.$variant.records.tsv"
  if [ -z "${FORCE:-}" ]; then
    if [ -f "$log" ] && grep -q '^TIME wall=' "$log"; then
      echo "SKIP $pair $variant (done)"
      return 0
    fi
    if [ -f "$log.status" ]; then
      echo "SKIP $pair $variant (failed earlier: $(cat "$log.status"))"
      return 0
    fi
  fi
  echo "RUN  $pair $variant $(date +%H:%M:%S)"
  if ( capped_cell "$log" "$CAP_MB" --coarse "$D/$coarse.chart" --truth "$D/$truth.chart" "$@" --holdout 0 \
       --records "$records" ); then
    gzip -f "$records" # 90 tables of every truth sounding: 7.4 MB plain, 2.3 MB stored
    echo "OK   $pair $variant $(grep '^TIME' "$log")"
  else
    echo "FAIL $pair $variant status=$? $(date +%H:%M:%S)" | tee "$log.status"
  fi
}

cell() {
  local pair=$1 variant=$2
  # shellcheck disable=SC2046
  run_cell "$pair" "$variant" $(variant_flags "$variant")
}

phase1() {
  for pair in "${PAIRS[@]}"; do
    cell "$pair" naive
    cell "$pair" sched
  done
}
phase2() {
  for pair in "${PAIRS[@]}"; do
    cell "$pair" coarseonly
    cell "$pair" strip
  done
}
phase3() {
  for pair in "${PAIRS[@]}"; do
    cell "$pair" earsonly
    cell "$pair" guardoff
  done
}

# Parallel workers: each phase is a list of "pair variant" tasks taken from one shared queue.
worker() {
  local phase=$1
  local -a tasks=()
  case $phase in
    1) for p in "${PAIRS[@]}"; do tasks+=("$p naive" "$p sched"); done ;;
    2) for p in "${PAIRS[@]}"; do tasks+=("$p coarseonly" "$p strip"); done ;;
    3) for p in "${PAIRS[@]}"; do tasks+=("$p earsonly" "$p guardoff"); done ;;
  esac
  local i
  for ((i = WORKER; i < ${#tasks[@]}; i += JOBS)); do
    # shellcheck disable=SC2086
    cell ${tasks[$i]}
  done
}

summarize() {
  python3 "$SUM" "$OUT" > "$OUT/summary.md"
  python3 "$SUM" --tsv "$OUT" > "$OUT/summary.tsv"
}

echo "== start $(date +%H:%M:%S) pairs=${#PAIRS[@]} jobs=$JOBS phases='${PHASES:-1 2 3}'"
for ph in ${PHASES:-1 2 3}; do
  for ((w = 0; w < JOBS; ++w)); do
    WORKER=$w worker "$ph" &
  done
  wait
  echo "== phase $ph finished $(date +%H:%M:%S)"
  summarize
done
echo "== all requested cells are done or marked failed: $(ls "$OUT" | grep -c '\.status$') failed, $(date +%H:%M:%S)"
