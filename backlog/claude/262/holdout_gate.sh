#!/usr/bin/env bash
# #261/#262: blind #161/#167 hold-out gate: plain TIN, product before (old binary) and after (new binary).
# usage: gate.sh OLD_BENCH NEW_BENCH OUTDIR   (JOBS=N; run it under a memory cgroup)
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 1
OLD=${1:?old bench}
NEW=${2:?new bench}
OUT=${3:?outdir}
SUM=backlog/glm/shape_gate/summarize_corpus_154.py
mkdir -p "$OUT/naive_ref" "$OUT/old_ref"
export OLD NEW OUT

cell() {
  local pair=$1 variant=$2 bin=$NEW surface=tension
  [ "$variant" = old ] && bin=$OLD
  [ "$variant" = naive ] && surface=naive
  local log=$OUT/$pair.$variant.txt
  grep -q '^TIME' "$log" 2>/dev/null && ! grep -q 'non-zero status' "$log" && return
  /usr/bin/time -f "TIME wall=%e rss=%M" "$bin" --coarse "${DATA:-data/enc/crossband}/${pair%__*}.chart" \
    --truth "${DATA:-data/enc/crossband}/${pair#*__}.chart" --variant "$surface" --holdout 0 \
    --records "$OUT/$pair.$variant.records.tsv" >/dev/null 2>"$log" || echo "FAIL $pair $variant"
}
export -f cell
grep -v '^#' corpus/holdout.txt | grep . | while read -r p; do printf '%s naive\n%s old\n%s new\n' "$p" "$p" "$p"; done |
  xargs -P "${JOBS:-3}" -L 1 bash -c 'cell "$0" "$1"'

# The summarizer compares every variant with the one called naive: once the plain TIN, once the old product.
for f in "$OUT"/*.txt "$OUT"/*.records.tsv; do
  b=$(basename "$f")
  ln -sf "../$b" "$OUT/naive_ref/$b"
  case $b in *.naive.*) ;; *) ln -sf "../$b" "$OUT/old_ref/${b/.old./.naive.}" ;; esac
done
python3 "$SUM" --pairs corpus/holdout.txt --variants naive,old,new "$OUT/naive_ref" >"$OUT/against_naive.md"
python3 "$SUM" --pairs corpus/holdout.txt --variants naive,new "$OUT/old_ref" >"$OUT/against_product.md"
