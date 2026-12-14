#!/usr/bin/env bash
# Re-run from this preserved worktree. Only the audit's own outputs are replaced.
set -euo pipefail
cd "$(dirname "$0")/../../.."
a=scratch/inverse/audit_1214
chart=/home/localadm/projects/leadline/data/enc/crossband/JP44MONC.chart
for probe in prefix reach star crossing order; do
  g++ -std=c++2a -O2 -Isrc "$a/$probe.cpp" build/release/libleadline_product.a -o "$a/$probe"
done
if [[ ${1:-} == --full ]]; then
  bash "$a/repeat.sh" > "$a/repeats.txt"
  bash "$a/site.sh"
  bash "$a/budget.sh" > "$a/budget.txt"
fi
for probe in prefix reach star crossing; do
  LL_DIAG=1 "$a/$probe" "$chart" > "$a/$probe.txt" 2>"$a/$probe.log"
done
bash "$a/checks.sh" > "$a/checks.txt"
python3 "$a/draw.py"
cat "$a"/{prefix,crossing,reach,checks}.txt
