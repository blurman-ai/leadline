#!/usr/bin/env bash
# Truth-isobath corpus: 17 pairs x 4 variants, sequential (JOBS=1), records for point-by-point A/B.
set -uo pipefail
cd "$(dirname "$0")/.."
OUT=diag/corpus_pos; D=data-local/crossband_typed; mkdir -p $OUT
mapfile -t PAIRS < <(sed -e "s/[[:space:]]*$//" -e "/^#/d" -e "/^$/d" backlog/glm/tension_gate/corpus_full.txt)
flags() { case $1 in naive) echo "--variant naive";; canonold) echo "--variant canonical --no-tension-ref-originals";;
  canonnew) echo "--variant canonical";; canonnewwarp) echo "--variant canonical --sched-profile-warp";; esac; }
echo "== start $(date +%T)"
for pair in "${PAIRS[@]}"; do for v in naive canonold canonnew canonnewwarp; do
  log=$OUT/$pair.$v.txt
  if [ -f "$log" ] && grep -q "^TIME" "$log"; then continue; fi
  c=${pair%__*}; t=${pair#*__}
  # shellcheck disable=SC2046
  ( ulimit -v $((3000*1024)); setarch -R /usr/bin/time -f "TIME wall=%e rss=%M" timeout 3600 ./build/release/crossband_bench \
      --coarse $D/$c.chart --truth $D/$t.chart $(flags $v) --densify-max-depth 0 --iso-records $OUT/$pair.$v.tsv ) >/dev/null 2>"$log"
  echo "$pair $v rc=$? $(grep "^TIME" $log)"
done; done
echo "== done $(date +%T)"
