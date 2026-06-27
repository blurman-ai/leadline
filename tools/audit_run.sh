#!/usr/bin/env bash
# Run audit over all tiles data/real_tiles/*.grid → report + anomaly aggregate. For overnight runs.
set -u
OUT="${1:-data/audit_report.txt}"
BIN="${BIN:-build/release/audit_grid}"  # release: batch measurement; predicate accuracy independent of -O
: > "$OUT"
n=0
for f in data/real_tiles/*.grid; do
  [ -e "$f" ] || continue
  "$BIN" "$f" >> "$OUT" 2>&1
  n=$((n + 1))
done
echo "tiles processed: $n  →  $OUT"
python3 tools/audit_summary.py "$OUT"
