#!/usr/bin/env bash
# #191 controlled crossband corpus. Uses the frozen #170/#167 pair list and #154/#167 two-axis
# shape-first summarizer. Variants separate the causal factors measured on GR3:
#   naive             — no insertion baseline
#   canonicalres      — resolution-only scheduler allocation + product tension heights (--no-sched-profile)
#   canonicaltopores  — raw resolution-only scheduler topology before the product height solve
#   canonicaltopo     — raw Dean-strip scheduler topology/initial heights before the product height solve
#   canonical         — final canonical: Dean-strip allocation/initial heights + product tension heights
#   tension           — dense tension reference, explicit #159 promoted defaults
# canonicaltopo* are bench-only diagnostic controls outside the product registry, not method-zoo surfaces.
# Resumable: JOBS=N, CAP_MB=6000, FORCE=1, ONLY=pair[,pair].
set -uo pipefail
cd "$(dirname "$0")/../../.."
BIN=${BIN:-./build/release/crossband_bench}
D=data/enc/crossband
OUT=backlog/glm/derivative_height_contract/corpus191_controls
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
FULL=backlog/glm/tension_gate/corpus_full.txt
CAP_MB=${CAP_MB:-6000}
JOBS=${JOBS:-3}
mkdir -p "$OUT"
[ -x "$BIN" ] || { echo "missing $BIN — build it: cmake --build build/release --target crossband_bench -j2" >&2; exit 2; }

mapfile -t PAIRS < <(sed -e 's/[[:space:]]*$//' -e '/^#/d' -e '/^$/d' "$FULL")
SELECTED=()
for pair in "${PAIRS[@]}"; do
  if [ -z "${ONLY:-}" ] || [[ ",$ONLY," == *",$pair,"* ]]; then
    SELECTED+=("$pair")
  fi
done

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
for pair in "${SELECTED[@]}"; do
  TASKS+=("$pair naive" "$pair canonicalres" "$pair canonicaltopores" "$pair canonicaltopo" "$pair canonical" "$pair tension")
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

VARIANTS=naive,canonicalres,canonicaltopores,canonicaltopo,canonical,tension
python3 "$SUM" --pairs corpus/tune.txt --variants "$VARIANTS" "$OUT" > "$OUT/summary_tune.md"
python3 "$SUM" --tsv --pairs corpus/tune.txt --variants "$VARIANTS" "$OUT" > "$OUT/summary_tune.tsv"
python3 "$SUM" --pairs corpus/holdout.txt --variants "$VARIANTS" "$OUT" > "$OUT/summary_holdout.md"
python3 "$SUM" --tsv --pairs corpus/holdout.txt --variants "$VARIANTS" "$OUT" > "$OUT/summary_holdout.tsv"
python3 "$SUM" --pairs "$FULL" --variants "$VARIANTS" "$OUT" > "$OUT/summary_full.md"
python3 "$SUM" --tsv --pairs "$FULL" --variants "$VARIANTS" "$OUT" > "$OUT/summary_full.tsv"
echo "== done $(date +%H:%M:%S): $(ls "$OUT" 2>/dev/null | grep -c '\.status$') failed"
