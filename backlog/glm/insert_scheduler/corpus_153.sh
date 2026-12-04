#!/usr/bin/env bash
# #153 corpus: naive against the canonical insertion scheduler over the 15 Band 3/4 -> Band 5 pairs
# (same pairs and budget 1024 as the binding #152 corpus). Nine variants per pair, budget 1024 unless
# the name says otherwise:
#   naive        — no insertion (the baseline)
#   sched        — scheduler defaults: ear guard on, link factor 1.0, both sources
#   coarseonly   — P1 coarse-face source alone: the control for the Lawson flips of 1024 insertions
#   guardoff     — scheduler with the ear sounding-guard disabled (--sched-guard 1.0)
#   strip        — the existing strip path taking flat ears in census order, same budget
#                  (--variant refine --strip-ears-shallow --depare-clamp --strip-budget 1024)
#   earsonly     — flat-ear source alone (--sched-ears-only)
#   link025      — scheduler with link factor 0.25, the strip path's constant (--sched-link 0.25)
#   sched4096    — scheduler defaults at budget 4096
#   guardoff4096 — scheduler, guard off, budget 4096
# Phases: 1 = naive + sched (the main table), 2 = coarseonly + guardoff + strip, 3 = earsonly + link025,
# 4 = the 4096 budgets. PHASES="1 2" limits the run.
# Resumable: a cell whose log ends in the "TIME wall=" line is skipped; a cell with a .status file
# failed and is not retried (FORCE=1 retries it). ONLY=pair[,pair] restricts the pairs (smoke runs).
# Every cell runs under a memory cap (CAP_MB, default 8000) and a 30-minute timeout; a cell is refused
# when the cap cannot be applied.
set -uo pipefail
cd "$(dirname "$0")/../../.."
BIN=./build_rel/crossband_bench
D=data/enc/crossband
OUT=backlog/glm/insert_scheduler/corpus153
SUM=backlog/glm/insert_scheduler/summarize_corpus_153.py
CAP_MB=${CAP_MB:-8000}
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
STRIP=(--variant refine --strip-ears-shallow --depare-clamp --strip-budget 1024)

# Runs one bench cell under the memory cap and writes "$log". Refuses the cell when the cap cannot be
# applied (an outer limit may already be lower — fine — but a failed ulimit must never mean "uncapped").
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
  /usr/bin/time -f "TIME wall=%e rss=%M" timeout 1800 "$BIN" "$@" >"$log.out" 2>"$log"
}

run_cell() {
  local pair=$1 variant=$2
  shift 2
  local coarse=${pair%__*} truth=${pair#*__} log="$OUT/$pair.$variant.txt"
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
  if ( capped_cell "$log" "$CAP_MB" --coarse "$D/$coarse.chart" --truth "$D/$truth.chart" "$@" ); then
    echo "OK   $pair $variant $(grep '^TIME' "$log")"
  else
    echo "FAIL $pair $variant status=$? $(date +%H:%M:%S)" | tee "$log.status"
  fi
}

summarize() {
  python3 "$SUM" "$OUT" > "$OUT/summary.tsv"
  grep '^#' "$OUT/summary.tsv"
}

phase1() {
  for pair in "${PAIRS[@]}"; do
    run_cell "$pair" naive --variant naive
    run_cell "$pair" sched --variant sched
  done
}
phase2() {
  for pair in "${PAIRS[@]}"; do
    run_cell "$pair" coarseonly --variant sched --sched-coarse-only
    run_cell "$pair" guardoff --variant sched --sched-guard 1.0
    run_cell "$pair" strip "${STRIP[@]}"
  done
}
phase3() {
  for pair in "${PAIRS[@]}"; do
    run_cell "$pair" earsonly --variant sched --sched-ears-only
    run_cell "$pair" link025 --variant sched --sched-link 0.25
  done
}
phase4() {
  for pair in "${PAIRS[@]}"; do
    run_cell "$pair" sched4096 --variant sched --sched-budget 4096
    run_cell "$pair" guardoff4096 --variant sched --sched-guard 1.0 --sched-budget 4096
  done
}

echo "== start $(date +%H:%M:%S) pairs=${#PAIRS[@]} phases='${PHASES:-1 2 3 4}'"
for ph in ${PHASES:-1 2 3 4}; do
  "phase$ph"
  echo "== phase $ph finished $(date +%H:%M:%S)"
  summarize
done
echo "== all requested cells are done or marked failed: $(ls "$OUT" | grep -c '\.status$') failed, $(date +%H:%M:%S)"
