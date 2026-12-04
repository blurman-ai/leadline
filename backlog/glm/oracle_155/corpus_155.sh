#!/usr/bin/env bash
# #155 oracle corpus: six coarse charts x budgets {256,1024,4096,16384}, plus one naive control per chart.
# Resumable: a log containing TIME wall= is complete; rerun this script to fill missing/failed cells.
set -u
cd "$(dirname "$0")/../../.."

OUT=backlog/glm/oracle_155/corpus155
BIN=build_rel/crossband_bench
JOBS=${JOBS:-4}
MEM_MB=${MEM_MB:-6000}
mkdir -p "$OUT"

if [ ! -x "$BIN" ]; then
  echo "missing $BIN — build Release first: cmake --build build_rel --target crossband_bench" >&2
  exit 1
fi

CHARTS=(
  "JP34NC8G:JP54NC8H"
  "GR3CFQQK:GR5QQK01"
  "GR4APP12:GR5V6K02"
  "NO3B1208:NO5D1211"
  "AU439145:AU5CPT01"
  "US3EC08M:US5BALAD"
)
BUDGETS=(256 1024 4096 16384)

run_cell() {
  local coarse=$1 truth=$2 name=$3
  shift 3
  local log="$OUT/${name}.txt"
  if [ -f "$log" ] && grep -q '^TIME wall=' "$log"; then
    return 0
  fi
  rm -f "$OUT/${name}.status" "$log"
  (
    ulimit -v $((MEM_MB * 1024))
    /usr/bin/time -f 'TIME wall=%e rss=%M' timeout 3600 "$BIN" \
      --coarse "data/enc/crossband/${coarse}.chart" --truth "data/enc/crossband/${truth}.chart" \
      --holdout 0 "$@" > /dev/null 2> "$log"
  )
  local rc=$?
  if [ $rc -ne 0 ]; then
    echo "rc=$rc" > "$OUT/${name}.status"
  fi
}

TASKS=()
for pair in "${CHARTS[@]}"; do
  coarse=${pair%%:*}
  truth=${pair##*:}
  TASKS+=("$coarse|$truth|$coarse.naive|--variant naive")
  for budget in "${BUDGETS[@]}"; do
    TASKS+=("$coarse|$truth|$coarse.oracle$budget|--variant oracle --oracle-budget $budget")
  done
done

export OUT BIN MEM_MB
pids=()
next=0
while [ $next -lt ${#TASKS[@]} ] || [ ${#pids[@]} -gt 0 ]; do
  while [ $next -lt ${#TASKS[@]} ] && [ ${#pids[@]} -lt "$JOBS" ]; do
    IFS='|' read -r coarse truth name args <<< "${TASKS[$next]}"
    # shellcheck disable=SC2086 # args are fixed numeric variant flags constructed above
    run_cell "$coarse" "$truth" "$name" $args &
    pids+=($!)
    echo "start $name"
    next=$((next + 1))
  done
  sleep 2
  live=()
  for pid in "${pids[@]}"; do
    if kill -0 "$pid" 2>/dev/null; then live+=("$pid"); fi
  done
  pids=("${live[@]}")
done

python3 backlog/glm/oracle_155/summarize_corpus_155.py "$OUT" > "$OUT/summary.md"
python3 backlog/glm/oracle_155/summarize_corpus_155.py --tsv "$OUT" > "$OUT/summary.tsv"
echo "oracle corpus done: $OUT"
