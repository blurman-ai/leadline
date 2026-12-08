#!/usr/bin/env bash
# Re-run the small review subset of the #191 corpus with a FIXED plot window so the six variant panels
# are visually comparable (the bench default centres each crop on the variant's own worst point, which
# differs across variants). Centre: the naive variant's worst reconstruction point of the same pair —
# the place where the baseline fails hardest. Results are deterministic; only the plot window changes.
# Resumable: JOBS=N, FORCE=1.
set -uo pipefail
cd "$(dirname "$0")/../../.."
BIN=./build/release/crossband_bench
D=data/enc/crossband
OUT=backlog/glm/derivative_height_contract/corpus191_controls/render
SRC=backlog/glm/derivative_height_contract/corpus191_controls
CAP_MB=${CAP_MB:-6000}
JOBS=${JOBS:-4}
mkdir -p "$OUT"
PAIRS="NO3B1208__NO5D1311 JP44MONC__JP54MONC GR4APP12__GR5V6K03 GR3CFQQK__GR5QQK08 AU439145__AU5HAS01 JP34NC8G__JP54NC8J"

variant_flags() {
  case $1 in
    naive) echo "--variant naive" ;;
    canonicalres) echo "--variant canonical --no-sched-profile" ;;
    canonicaltopores) echo "--variant canonicaltopo --no-sched-profile" ;;
    canonicaltopo) echo "--variant canonicaltopo" ;;
    canonical) echo "--variant canonical" ;;
    tension) echo "--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0" ;;
    *) return 1 ;;
  esac
}

run_cell() {
  local pair=$1 variant=$2 center=$3
  local coarse=${pair%__*} truth=${pair#*__}
  local plot="$OUT/$pair.$variant.plot" log="$OUT/$pair.$variant.txt"
  if [ -z "${FORCE:-}" ] && [ -f "$plot.gz" ]; then echo "SKIP $pair $variant"; return 0; fi
  echo "RUN  $pair $variant $(date +%H:%M:%S)"
  # shellcheck disable=SC2046
  if ( ulimit -v $((CAP_MB * 1024)) 2>/dev/null; "$BIN" --coarse "$D/$coarse.chart" --truth "$D/$truth.chart" \
       $(variant_flags "$variant") --densify-max-depth 0 --holdout 0 \
       --plot-center $center --holdout-plot "$plot" ) >"$log.out" 2>"$log"; then
    rm -f "$log.out"; gzip -f "$plot"
    echo "OK   $pair $variant"
  else
    echo "FAIL $pair $variant status=$?" | tee "$log.status"
  fi
}

TASKS=()
for pair in $PAIRS; do
  center=$(zcat "$SRC/$pair.naive.plot.gz" | awk '$1=="META"{for(i=2;i<=NF;i++){if($i~/^worst_x/)wx=substr($i,9); if($i~/^worst_y/)wy=substr($i,9)}; print wx, wy}')
  echo "center $pair = $center"
  for v in naive canonicalres canonicaltopores canonicaltopo canonical tension; do
    TASKS+=("$pair|$v|$center")
  done
done

active=0
for t in "${TASKS[@]}"; do
  pair=${t%%|*}; rest=${t#*|}; v=${rest%%|*}; center=${rest#*|}
  run_cell "$pair" "$v" "$center" &
  active=$((active + 1))
  if [ "$active" -ge "$JOBS" ]; then wait -n; active=$((active - 1)); fi
done
wait
echo "== render cells done: $(ls "$OUT"/*.plot.gz 2>/dev/null | wc -l)/36 plots, $(ls "$OUT"/*.status 2>/dev/null | wc -l) failed"
