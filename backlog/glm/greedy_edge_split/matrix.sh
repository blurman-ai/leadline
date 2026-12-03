#!/usr/bin/env bash
# Historical measurement script: the rejected greedy operator was removed from the live tree after the negative corpus verdict; rerun from c562fbb or earlier.
# Five-patch smoke matrix for the SELECTED greedy edge-split mechanism.
# Historical ablation flags are intentionally gone; their commands and numbers live in LAB_LOG.md.
set -e
cd "$(dirname "$0")/../../.."
BIN=./build_rel/patch_lab
D=data/enc/crossband
OUT=backlog/glm/greedy_edge_split/logs
mkdir -p "$OUT"

patch_args() {
  case "$1" in
    P1) echo "curvy" ;;
    P2) echo "--chart $D/JP44MONC.chart --wx 600 1700 --wy 3500 4300 --holdout 5" ;;
    P3) echo "--chart $D/GR4APP12.chart --truth-chart $D/GR5V6K02.chart --wx 3900 6900 --wy 10400 12300" ;;
    P4) echo "--chart $D/NO5D1211.chart --wx 1900 2400 --wy 3000 3700" ;;
    P5) echo "--chart $D/trench_80.chart --truth-grid tests/fixtures/real/trench_80.grid" ;;
  esac
}
budget() { case "$1" in P1) echo 20 ;; *) echo 100 ;; esac; }

for p in P1 P2 P3 P4 P5; do
  for v in base selected; do
    log="$OUT/${p}_${v}.txt"
    extra=""
    if [ "$v" = selected ]; then
      extra="--gs $(budget "$p") --gs-sigma 0.05 --gs-mu-rel 0.1"
    fi
    # shellcheck disable=SC2046
    $BIN $(patch_args "$p") --topk 0 --inv $extra >"$log" 2>&1
    printf '%-3s %-9s %s\n' "$p" "$v" "$(grep -m1 '^GREEDY' "$log" | cut -c1-110)"
  done
done
