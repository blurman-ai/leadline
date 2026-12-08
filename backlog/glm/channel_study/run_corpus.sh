#!/usr/bin/env bash
# Resumable regression corpus of the channel / fairway / thalweg study (IDLE_TASK.md, research question 3).
#
#   bash backlog/glm/channel_study/run_corpus.sh                  # default variants -> runs/<TAG>/
#   TAG=thalweg2 VARIANTS=custom EXTRA_FLAGS="--tension --tension-thalweg 2.0" bash .../run_corpus.sh
#   TAG=check CORPUS_GROUPS=crossband ONLY=US3EC08M VARIANTS=tension JOBS=1 bash .../run_corpus.sh
#
# Knobs (environment):
#   TAG=corpus        name of the snapshot directory under runs/
#   VARIANTS=...      comma-separated variants (default tension,naive,tension_thalweg1; `custom` = EXTRA_FLAGS)
#   CORPUS_GROUPS=...        comma-separated groups (default probe,crossband,focus)
#   ONLY=...          comma-separated chart / pair filter (default: all)
#   JOBS=2            parallel cells        FORCE=1  re-run cells already recorded as ok
#   EXTRA_FLAGS="..." flags of the `custom` variant, appended to the tool's base flags
#   XB_VARIANT=tension  crossband_bench base variant of `custom` (naive | tension | refine | relax | sched)
#
# Groups and cells (each cell = one run_capped.sh call: capped at 6 GB, timeout 1800 s, logged on disk):
#   probe      naive_worst_probe on the 5 probe charts         runs/<TAG>/probe/<chart>.<variant>.txt (+ .log/.out)
#   crossband  crossband_bench on the 5 coarse->Band-5 pairs   runs/<TAG>/crossband/<pair>.<variant>.log (+ .out)
#   focus      naive_worst_probe on the channel/harbour charts runs/<TAG>/focus/<chart>.<variant>.txt (+ .log/.out)
# A cell recorded `ok` in runs/<TAG>/status.tsv is skipped unless FORCE=1. Compare two snapshots with
# compare_corpus.py.
set -uo pipefail

cd "$(dirname "$0")/../../.." || exit 2

ROOT=backlog/glm/channel_study
RUNS=$ROOT/runs
D=data/enc/crossband
TAG=${TAG:-corpus}
OUTDIR=$RUNS/$TAG
VARIANTS=${VARIANTS:-tension,naive,tension_thalweg1}
CORPUS_GROUPS=${CORPUS_GROUPS:-probe,crossband,focus}
JOBS=${JOBS:-2}
STATUS="$OUTDIR/status.tsv"
PROBE_BIN=./build_rel/naive_worst_probe
XB_BIN=./build_rel/crossband_bench

PROBE_CHARTS=(GR4APP12 GR3CFQQK US3EC08M AU439145 JP34NC8G)
PAIRS=(GR4APP12__GR5V6K02 GR3CFQQK__GR5QQK01 US3EC08M__US5BALAD AU439145__AU5CPT01 JP34NC8G__JP54NC8H)
# Channel / harbour focus charts of IDLE_TASK.md, "Real Data Available" item 1 (Band-3/4 bays are in `probe`).
# `tests/fixtures/real/enc_us5ny1cm_sub.chart` is NOT here on purpose: it is a tiny unit-test subset and
# naive_worst_probe has no bracketed strip to hold out on it ("no strip for holdout") -- look at it with
# section_profile / the tests instead.
FOCUS_CHARTS=(trench_80 US5BALAD US5BALAE US5BALAF AU5CPT01 GR5V6K02 JP54NC8H)

for bin in "$PROBE_BIN" "$XB_BIN"; do
  if [ ! -x "$bin" ]; then
    echo "missing $bin — build it: cmake --build build_rel --target crossband_bench naive_worst_probe -j6" >&2
    exit 2
  fi
done

# Variant -> flags of naive_worst_probe
probe_flags() {
  case $1 in
    naive)            echo "" ;;
    tension)          echo "--tension" ;;
    tension_thalweg1) echo "--tension --tension-thalweg 1.0" ;;
    custom)           echo "${EXTRA_FLAGS:-}" ;;
    *) return 1 ;;
  esac
}

# Variant -> flags of crossband_bench
xb_flags() {
  case $1 in
    naive)            echo "--variant naive" ;;
    tension)          echo "--variant tension" ;;
    tension_thalweg1) echo "--variant tension --tension-thalweg 1.0" ;;
    custom)           echo "--variant ${XB_VARIANT:-tension} ${EXTRA_FLAGS:-}" ;;
    *) return 1 ;;
  esac
}

# Wait until fewer than $JOBS cells are running
throttle() {
  while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do
    wait -n 2>/dev/null || true
  done
}

# The status line starts with `ok<TAB>`; a cell that failed earlier has no ok line and is retried.
cell_done() {
  local key
  printf -v key 'ok\t%s\t%s\t%s\t' "$1" "$2" "$3"
  [ -f "$STATUS" ] && grep -qF -- "$key" "$STATUS"
}

# status<TAB>group<TAB>item<TAB>variant<TAB>wall<TAB>rss<TAB>rc
launch() {
  local group=$1 item=$2 variant=$3 stem=$4
  shift 4
  mkdir -p "$(dirname "$stem")" || return 2
  local rc=0
  # shellcheck disable=SC2086
  bash "$ROOT/run_capped.sh" -n "${stem#"$RUNS"/}" -- "$@" || rc=$?
  local wall=? rss=?
  read -r _ wall rss < <(grep '^TIME wall=' "$stem.log" 2>/dev/null | sed 's/wall=/ /; s/rss=/ /')
  if [ "$rc" -eq 0 ]; then
    printf 'ok\t%s\t%s\t%s\t%s\t%s\t%s\n' "$group" "$item" "$variant" "$wall" "$rss" "$rc" >>"$STATUS"
  else
    printf 'FAIL\t%s\t%s\t%s\t%s\t%s\t%s\n' "$group" "$item" "$variant" "$wall" "$rss" "$rc" >>"$STATUS"
  fi
}

# One naive_worst_probe cell: probe_cell GROUP CHART VARIANT
probe_cell() {
  local group=$1 chart=$2 variant=$3
  local flags
  flags=$(probe_flags "$variant") || { echo "unknown variant: $variant" >&2; return 2; }
  local stem="$OUTDIR/$group/$chart.$variant"
  # shellcheck disable=SC2086
  launch "$group" "$chart" "$variant" "$stem" "$PROBE_BIN" "$D/$chart.chart" --out "$stem.txt" --step 25 --no-fused $flags
}

# One crossband_bench cell: xb_cell PAIR VARIANT
xb_cell() {
  local pair=$1 variant=$2
  local coarse=${pair%__*} truth=${pair#*__}
  local flags
  flags=$(xb_flags "$variant") || { echo "unknown variant: $variant" >&2; return 2; }
  local stem="$OUTDIR/crossband/$pair.$variant"
  # shellcheck disable=SC2086
  launch crossband "$pair" "$variant" "$stem" $XB_BIN --coarse "$D/$coarse.chart" --truth "$D/$truth.chart" --holdout 0 $flags
}

in_list() {
  [ -z "${2:-}" ] || [[ ",$2," == *",$1,"* ]]
}

mkdir -p "$OUTDIR"
for variant in ${VARIANTS//,/ }; do
  for group in ${CORPUS_GROUPS//,/ }; do
    case $group in
      probe) items=("${PROBE_CHARTS[@]}") ;;
      crossband) items=("${PAIRS[@]}") ;;
      focus) items=("${FOCUS_CHARTS[@]}") ;;
      *) echo "unknown group: $group" >&2; exit 2 ;;
    esac
    for item in "${items[@]}"; do
      in_list "$item" "${ONLY:-}" || continue
      if [ -z "${FORCE:-}" ] && cell_done "$group" "$item" "$variant"; then
        echo "SKIP $group $item $variant (done)"
        continue
      fi
      throttle
      echo "RUN  $group $item $variant $(date +%H:%M:%S)"
      if [ "$group" = crossband ]; then
        xb_cell "$item" "$variant" &
      else
        probe_cell "$group" "$item" "$variant" &
      fi
    done
  done
done
wait

echo "=== $TAG: ok=$(grep -c '^ok' "$STATUS" 2>/dev/null) FAIL=$(grep -c '^FAIL' "$STATUS" 2>/dev/null) -> $OUTDIR ==="
grep '^FAIL' "$STATUS" 2>/dev/null
[ "$(grep -c '^FAIL' "$STATUS" 2>/dev/null)" -eq 0 ]
