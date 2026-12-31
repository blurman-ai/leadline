#!/usr/bin/env bash
# #314/#316: hold-out gate of #161 on the 12 frozen pairs. Variants: naive; before314 (master with the sources of
# 8d075685 taken back); master; wide (the bend read over the width of the strip); off (master without the rule).
# usage: holdout_gate.sh BINDIR OUTDIR   (BINDIR holds crossband_bench as before314, master and wide)
# The solver takes up to 8 threads, as many as the cores it may use, so a cell is held to the two cores of its slot in
# CORES. The hidden isobath depends on the coarse chart alone: it is measured on the first pair of that chart only.
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 1
BINS=${1:?bindir}
OUT=${2:?outdir}
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
DATA=${DATA:-data/enc/crossband}
CORES=${CORES:-0,2 4,6 8,10 12,14 16,17}
mkdir -p "$OUT"
export BINS OUT DATA CORES
PAIRS=$(grep -v '^#' corpus/holdout.txt | grep .)
FIRST=$(awk -F__ '!seen[$1]++' <<<"$PAIRS")
export FIRST

cell() {
  local pair=$1 variant=$2 bin=$BINS/$2 flags="--variant tension" cores
  read -ra cores <<<"$CORES"
  case $variant in
    naive) bin=$BINS/master flags="--variant naive" ;;
    off) bin=$BINS/master flags="--variant tension --tension-curv-gain 0" ;;
  esac
  grep -qx "$pair" <<<"$FIRST" && flags="$flags --holdout 0"
  local log=$OUT/$pair.$variant.txt
  grep -q '^TIME' "$log" 2>/dev/null && ! grep -q 'non-zero status' "$log" && return
  # shellcheck disable=SC2086
  taskset -c "${cores[$SLOT]}" /usr/bin/time -f "TIME wall=%e rss=%M" "$bin" --coarse "$DATA/${pair%__*}.chart" \
    --truth "$DATA/${pair#*__}.chart" $flags --records "$OUT/$pair.$variant.records.tsv" >/dev/null 2>"$log" ||
    echo "FAIL $pair $variant"
}
export -f cell
# The largest charts last.
for coarse in JP44MONC JP34NC8G GR4APP12 US3EC08M GR3CFQQK AU439145 NO3B1208; do
  for v in ${VARIANTS:-naive before314 master wide off}; do
    grep "^${coarse}__" <<<"$PAIRS" | sed "s/$/ $v/"
  done
done | xargs --process-slot-var=SLOT -P "$(wc -w <<<"$CORES")" -L 1 bash -c 'cell "$0" "$1"'

for log in "$OUT"/*.txt; do
  grep -q '^XB holdout ' "$log" && continue
  b=$(basename "$log")
  first=$(grep "^${b%%__*}__" <<<"$FIRST")
  grep '^XB holdout' "$OUT/$first.${b#*.}" >>"$log"
done

# The summarizer compares every variant with the one called naive, so each reference gets a folder of its own.
report() { # reference, title, variants
  local ref=$1 title=$2 names=naive
  shift 2
  mkdir -p "$OUT/$title.d"
  for v in "$ref" "$@"; do
    local as=$v
    [ "$v" = "$ref" ] && as=naive || names=$names,$v
    for f in "$OUT"/*."$v".txt "$OUT"/*."$v".records.tsv; do
      b=$(basename "$f")
      ln -sf "../$b" "$OUT/$title.d/${b/.$v./.$as.}"
    done
  done
  python3 "$SUM" --pairs corpus/holdout.txt --variants "$names" "$OUT/$title.d" >"$OUT/$title.md"
}
report naive against_naive before314 master wide off
report before314 314_against_before master
report master 316_against_master wide off
report off 316_against_off master wide
