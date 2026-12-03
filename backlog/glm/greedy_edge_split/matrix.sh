#!/usr/bin/env bash
# Five-patch ablation matrix for the greedy edge-split study.
# Usage: bash matrix.sh [variant ...]      (default: all variants below)
# Writes one raw patch_lab log per row under backlog/glm/greedy_edge_split/logs/.
set -e
cd "$(dirname "$0")/../../.."
BIN=./build_rel/patch_lab
D=data/enc/crossband
OUT=backlog/glm/greedy_edge_split/logs
mkdir -p "$OUT"

# Patch definitions (same windows as backlog/glm/elastic_kinks/suite.sh).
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

variant_args() {
  case "$1" in
    base) echo "" ;;
    split) echo "--gs $(budget "$2") --gs-no-z --gs-no-flip" ;;
    z002) echo "--gs $(budget "$2") --gs-no-flip --gs-sigma 0.02" ;;
    z005) echo "--gs $(budget "$2") --gs-no-flip --gs-sigma 0.05" ;;
    z010) echo "--gs $(budget "$2") --gs-no-flip --gs-sigma 0.10" ;;
    flips) echo "--gs $(budget "$2") --gs-no-z" ;;
    full) echo "--gs $(budget "$2") --gs-sigma 0.05" ;;
    win) echo "--gs $(budget "$2") --gs-sigma 0.02 --gs-flip-sliver" ;;
    win05) echo "--gs $(budget "$2") --gs-sigma 0.05 --gs-flip-sliver" ;;
    batch) echo "--gs $(budget "$2") --gs-sigma 0.05 --gs-flip-sliver --gs-batch" ;;
    xy) echo "--gs $(budget "$2") --gs-sigma 0.05 --gs-flip-sliver --gs-xy --gs-xy-steps 1000" ;;
    mur01) echo "--gs $(budget "$2") --gs-sigma 0.05 --gs-flip-sliver --gs-mu-rel 0.1" ;;
    mur1) echo "--gs $(budget "$2") --gs-sigma 0.05 --gs-flip-sliver --gs-mu-rel 1.0" ;;
    sliver) echo "--gs $(budget "$2") --gs-no-flip --gs-sigma 0.05 --gs-order sliver" ;;
    len) echo "--gs $(budget "$2") --gs-no-flip --gs-sigma 0.05 --gs-order len" ;;
  esac
}

VARIANTS=("$@")
if [ ${#VARIANTS[@]} -eq 0 ]; then
  VARIANTS=(base split z002 z005 z010 flips full batch xy sliver len win win05 mur01 mur1)
fi

for p in P1 P2 P3 P4 P5; do
  for v in "${VARIANTS[@]}"; do
    log="$OUT/${p}_${v}.txt"
    # shellcheck disable=SC2046
    $BIN $(patch_args "$p") --topk 0 --inv $(variant_args "$v" "$p") >"$log" 2>&1
    printf '%-3s %-7s %s\n' "$p" "$v" "$(grep -m1 '^GREEDY' "$log" | cut -c1-110)"
  done
done
