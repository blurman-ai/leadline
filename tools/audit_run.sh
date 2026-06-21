#!/usr/bin/env bash
# Прогон аудита по всем тайлам data/real_tiles/*.grid → отчёт + агрегат аномалий. Для ночного прогона.
set -u
OUT="${1:-data/audit_report.txt}"
BIN="${BIN:-build/release/audit_grid}"  # release: батч-замер; точность предикатов не зависит от -O
: > "$OUT"
n=0
for f in data/real_tiles/*.grid; do
  [ -e "$f" ] || continue
  "$BIN" "$f" >> "$OUT" 2>&1
  n=$((n + 1))
done
echo "прогнано тайлов: $n  →  $OUT"
python3 tools/audit_summary.py "$OUT"
