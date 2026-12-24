#!/usr/bin/env bash
# #258: blind #161/#167 hold-out gate, product surface without (off) and with (on) channel beds.
# usage: holdout_gate.sh OUTDIR   (JOBS=N; run it under a memory cgroup)
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 1
BIN=${BIN:-build/release/crossband_bench}
OUT=${1:?outdir}
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
mkdir -p "$OUT/naive_ref" "$OUT/off_ref"
export BIN OUT

cell() {
  local pair=$1 variant=$2 flags
  case $variant in
    naive) flags="--variant naive" ;;
    off) flags="--variant tension --tension-no-channel-beds" ;;
    on) flags="--variant tension --tension-channel-beds" ;;
  esac
  local log=$OUT/$pair.$variant.txt
  grep -q '^TIME' "$log" 2>/dev/null && return
  # shellcheck disable=SC2086
  /usr/bin/time -f "TIME wall=%e rss=%M" "$BIN" --coarse "${DATA:-data/enc/crossband}/${pair%__*}.chart" \
    --truth "${DATA:-data/enc/crossband}/${pair#*__}.chart" $flags --holdout 0 \
    --records "$OUT/$pair.$variant.records.tsv" >/dev/null 2>"$log" || echo "FAIL $pair $variant"
}
export -f cell
grep -v '^#' corpus/holdout.txt | grep . | while read -r p; do printf '%s naive\n%s off\n%s on\n' "$p" "$p" "$p"; done |
  xargs -P "${JOBS:-3}" -L 1 bash -c 'cell "$0" "$1"'

# The summarizer compares every variant with the one called naive: once the plain TIN, once the old product.
for f in "$OUT"/*.txt "$OUT"/*.records.tsv; do
  b=$(basename "$f")
  ln -sf "../$b" "$OUT/naive_ref/$b"
  case $b in *.naive.*) ;; *) ln -sf "../$b" "$OUT/off_ref/${b/.off./.naive.}" ;; esac
done
python3 "$SUM" --pairs corpus/holdout.txt --variants naive,off,on "$OUT/naive_ref" >"$OUT/against_naive.md"
python3 "$SUM" --pairs corpus/holdout.txt --variants naive,on "$OUT/off_ref" >"$OUT/against_product.md"
