#!/usr/bin/env bash
# Resumable overnight study of the tensioned biharmonic TIN surface (`tension_surface`).
#
# Writes every single cell incrementally to disk under `backlog/glm/tension_study/runs/`.
# Resume semantics:
#   - A cell whose `.log` file contains `^TIME wall=` is complete and skipped (`SKIP ... (done)`).
#   - A cell with a `.status` file failed earlier and is skipped unless `FORCE=1`.
#   - After every phase (and on exit), `summarize_tension_study.py` regenerates the TSV tables
#     and refreshes the auto-generated tables in `REPORT.md` without overwriting prose.
#
# Environment knobs:
#   PHASES="1 2 3"   — subset of phases to run (default: "1 2 3")
#   ONLY=GR4APP12    — comma-separated chart or pair filter (optional)
#   CAP_MB=6000      — virtual memory cap per process in MB (default: 6000; refuses if uncapped)
#   TIMEOUT_S=1800   — per-cell wall timeout in seconds (default: 1800)
#   JOBS=2           — parallel workers within a phase (default: 2)
#   FORCE=1          — re-run already completed or failed cells
set -uo pipefail
cd "$(dirname "$0")/../../.."

PROBE_BIN=./build_rel/naive_worst_probe
XB_BIN=./build_rel/crossband_bench
D=data/enc/crossband
ROOT=backlog/glm/tension_study
RUNS="$ROOT/runs"
SUM="$ROOT/summarize_tension_study.py"

CAP_MB=${CAP_MB:-6000}
TIMEOUT_S=${TIMEOUT_S:-1800}
JOBS=${JOBS:-2}
PHASES=${PHASES:-"1 2 3"}

mkdir -p "$RUNS/probe" "$RUNS/crossband" "$ROOT/prototypes"

for bin in "$PROBE_BIN" "$XB_BIN"; do
  if [ ! -x "$bin" ]; then
    echo "missing $bin — build it: cmake --build build_rel --target crossband_bench naive_worst_probe -j4" >&2
    exit 2
  fi
done

ALL_CHARTS=(GR4APP12 US3EC08M JP34NC8G GR3CFQQK NO3B1208 AU439145)
CORE_CHARTS=(GR4APP12 US3EC08M JP34NC8G GR3CFQQK)
ALL_PAIRS=(
  GR4APP12__GR5V6K02
  US3EC08M__US5BALAD
  JP34NC8G__JP54NC8H
  GR3CFQQK__GR5QQK01
  NO3B1208__NO5D1211
  AU439145__AU5CPT01
)

match_only() {
  local item=$1
  if [ -z "${ONLY:-}" ]; then
    return 0
  fi
  [[ ",$ONLY," == *",$item,"* ]]
}

# Variant -> extra flags for naive_worst_probe
probe_flags() {
  case $1 in
    naive)            echo "" ;;
    tension_s0.5)     echo "--tension --tension-scale 0.5" ;;
    tension_s1.0)     echo "--tension --tension-scale 1.0" ;;
    tension_s2.5)     echo "--tension --tension-scale 2.5" ;;
    tension_s5.0)     echo "--tension --tension-scale 5.0" ;;
    tension_s10.0)    echo "--tension --tension-scale 10.0" ;;
    tension_odt0)     echo "--tension --tension-scale 2.5 --tension-odt 0" ;;
    tension_d3)         echo "--tension --tension-scale 2.5 --tension-density 3.0 --tension-max-free 60000" ;;
    tension_d3_pcg1000) echo "--tension --tension-scale 2.5 --tension-density 3.0 --tension-max-free 60000 --tension-pcg 1000" ;;
    tension_pcg500)     echo "--tension --tension-scale 2.5 --tension-pcg 500" ;;
    tension_warm0)      echo "--tension --tension-scale 2.5 --tension-warm 0" ;;
    tension_nodepare)   echo "--tension --tension-scale 2.5 --tension-no-depare" ;;
    *) return 1 ;;
  esac
}

# Variant -> extra flags for crossband_bench
xb_flags() {
  case $1 in
    naive)            echo "--variant naive" ;;
    tension_s0.5)     echo "--variant tension --tension-scale 0.5" ;;
    tension_s1.0)     echo "--variant tension --tension-scale 1.0" ;;
    tension_s2.5)     echo "--variant tension --tension-scale 2.5" ;;
    tension_s5.0)     echo "--variant tension --tension-scale 5.0" ;;
    tension_s10.0)    echo "--variant tension --tension-scale 10.0" ;;
    tension_odt0)     echo "--variant tension --tension-scale 2.5 --tension-odt 0" ;;
    tension_d3)          echo "--variant tension --tension-scale 2.5 --tension-density 3.0 --tension-max-free 60000" ;;
    tension_nodepare)    echo "--variant tension --tension-scale 2.5 --tension-no-depare" ;;
    tension_navier_p1.5) echo "--variant tension --tension-scale 2.5 --tension-navier-contours --tension-power 1.5" ;;
    *) return 1 ;;
  esac
}

capped_exec() {
  local log=$1 out=$2
  shift 2
  ulimit -v $((CAP_MB * 1024)) 2>/dev/null
  local now
  now=$(ulimit -v)
  if [ "$now" = "unlimited" ] || [ "$now" -gt $((CAP_MB * 1024)) ]; then
    echo "REFUSE: memory cap not applied (limit=$now)" >&2
    return 97
  fi
  /usr/bin/time -f "TIME wall=%e rss=%M" timeout "$TIMEOUT_S" "$@" >"$out" 2>"$log"
}

run_probe_cell() {
  local chart=$1 variant=$2
  local stem="$RUNS/probe/${chart}.${variant}"
  local log="${stem}.log"
  local data="${stem}.txt"
  if [ -z "${FORCE:-}" ]; then
    if [ -f "$log" ] && grep -q '^TIME wall=' "$log" && [ -f "$data" ]; then
      echo "SKIP probe $chart $variant (done)"
      return 0
    fi
    if [ -f "${log}.status" ]; then
      echo "SKIP probe $chart $variant (failed earlier: $(cat "${log}.status"))"
      return 0
    fi
  fi
  rm -f "${log}.status"
  local flags
  flags=$(probe_flags "$variant") || { echo "unknown probe variant: $variant" >&2; return 2; }
  echo "RUN  probe $chart $variant $(date +%H:%M:%S)"
  # shellcheck disable=SC2086
  if ( capped_exec "$log" "${stem}.stdout" "$PROBE_BIN" "$D/${chart}.chart" --out "$data" --step 25 --no-fused $flags ); then
    echo "OK   probe $chart $variant $(grep '^TIME' "$log")"
  else
    local rc=$?
    echo "FAIL probe $chart $variant status=$rc $(date +%H:%M:%S)" | tee "${log}.status"
  fi
}

run_xb_cell() {
  local pair=$1 variant=$2
  local coarse=${pair%__*} truth=${pair#*__}
  local stem="$RUNS/crossband/${pair}.${variant}"
  local log="${stem}.log"
  local out="${stem}.out"
  if [ -z "${FORCE:-}" ]; then
    if [ -f "$log" ] && grep -q '^TIME wall=' "$log"; then
      echo "SKIP xb $pair $variant (done)"
      return 0
    fi
    if [ -f "${log}.status" ]; then
      echo "SKIP xb $pair $variant (failed earlier: $(cat "${log}.status"))"
      return 0
    fi
  fi
  rm -f "${log}.status"
  local flags
  flags=$(xb_flags "$variant") || { echo "unknown xb variant: $variant" >&2; return 2; }
  echo "RUN  xb $pair $variant $(date +%H:%M:%S)"
  # shellcheck disable=SC2086
  if ( capped_exec "$log" "$out" "$XB_BIN" --coarse "$D/${coarse}.chart" --truth "$D/${truth}.chart" --holdout 0 $flags ); then
    echo "OK   xb $pair $variant $(grep '^TIME' "$log")"
  else
    local rc=$?
    echo "FAIL xb $pair $variant status=$rc $(date +%H:%M:%S)" | tee "${log}.status"
  fi
}

# Wait until fewer than $JOBS background jobs are active
throttle() {
  while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do
    wait -n 2>/dev/null || true
  done
}

summarize() {
  if [ -f "$SUM" ]; then
    python3 "$SUM" --runs "$RUNS" --out-dir "$ROOT" --report "$ROOT/REPORT.md" || true
  fi
}

phase1() {
  echo "=== Phase 1: Baseline & default tension per-sample probes (6 charts) ==="
  for chart in "${ALL_CHARTS[@]}"; do
    match_only "$chart" || continue
    for variant in naive tension_s2.5; do
      throttle
      run_probe_cell "$chart" "$variant" &
    done
  done
  wait
  summarize
}

phase2() {
  echo "=== Phase 2: Tension-scale spectrum & ablation per-sample probes (core 4 charts) ==="
  for chart in "${CORE_CHARTS[@]}"; do
    match_only "$chart" || continue
    for variant in tension_s0.5 tension_s1.0 tension_s5.0 tension_s10.0 tension_odt0 tension_d3 tension_d3_pcg1000 tension_pcg500 tension_warm0 tension_nodepare; do
      throttle
      run_probe_cell "$chart" "$variant" &
    done
  done
  wait
  summarize
}

phase3() {
  echo "=== Phase 3: Cross-band 2-axis sweep (shape + Band-5 depth guard, 6 pairs) ==="
  for pair in "${ALL_PAIRS[@]}"; do
    local coarse=${pair%__*}
    if ! match_only "$pair" && ! match_only "$coarse"; then
      continue
    fi
    local variants=(naive tension_s0.5 tension_s1.0 tension_s2.5 tension_s5.0 tension_s10.0 tension_odt0 tension_d3 tension_nodepare tension_navier_p1.5)
    if [ "$coarse" = "NO3B1208" ]; then
      variants=(naive tension_s2.5)
    fi
    for variant in "${variants[@]}"; do
      throttle
      run_xb_cell "$pair" "$variant" &
    done
  done
  wait
  summarize
}

trap summarize EXIT

for p in $PHASES; do
  case $p in
    1) phase1 ;;
    2) phase2 ;;
    3) phase3 ;;
    *) echo "unknown phase: $p" >&2; exit 2 ;;
  esac
done

echo "=== Done requested phases: $PHASES ==="
