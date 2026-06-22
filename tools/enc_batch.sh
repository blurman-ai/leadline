#!/usr/bin/env bash
# Прогон продукта по ВСЕМ скачанным реальным ENC: S-57 → sparse.chart → chart_audit. Сводка инвариантов/
# land/DEPARE по каждой карте. Резюмируемо (.chart кэшируется). Для валидации на масштабе реальных карт.
set -u
OUT="${1:-data/enc_batch_report.txt}"
: > "$OUT"
n=0
for d in data/enc/ENC_ROOT/*/; do
  cell=$(basename "$d")
  f="$d/$cell.000"
  [ -e "$f" ] || continue
  chart="data/enc/$cell.chart"
  if [ ! -e "$chart" ]; then
    OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" \
      python3 tools/enc_to_chart.py "$f" "$chart" >/dev/null 2>&1 || { echo "$cell CONVERT_FAIL" >> "$OUT"; continue; }
  fi
  line=$(timeout 200 ./build/release/chart_audit "$chart" 2>&1 | grep -E "ИНВАРИ|LAND MASK|DEPARE in|поверхность" | tr '\n' ' ')
  echo "$cell band=${cell:2:1} | $line" >> "$OUT"
  n=$((n + 1))
done
echo "прогнано: $n  →  $OUT"
python3 tools/enc_batch_summary.py "$OUT" 2>/dev/null || true
