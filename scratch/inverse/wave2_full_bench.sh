#!/usr/bin/env bash
# wave2_full_bench.sh — Full-chart (--plot-full) holdout shape & accuracy harness for #195 Wave 2.
# Eliminates the moving-window bias of cropped --holdout-plot: evaluates iso_quality across 100% of
# the chart's hidden and reconstructed isobath, and asserts REF metrics are identical across runs.
set -euo pipefail
cd /home/localadm/.codex/worktrees/195-inverse/leadline
D=/home/localadm/projects/leadline/data/enc/crossband
OUT=data-local/inverse/wave2_baseline
mkdir -p "$OUT"

tag="${1:-cand}"
shift || true

printf "%-14s %-8s %-18s %-45s\n" "case" "mode" "d1 / p95 (m)" "full-chart iso_quality (T10 / T3 / spk / wigR / gate)"
for spec in "GR4APP12:20" "GR4APP12:10" "NO5D1211:20" "JP44MONC:10"; do
  name="${spec%%:*}"
  lvl="${spec##*:}"
  ch="$D/${name}.chart"
  pfx="$OUT/${name}_h${lvl}_${tag}"
  ./build/release/crossband_bench --coarse "$ch" --truth "$ch" --variant canonical --holdout "$lvl" \
    --plot-full --holdout-plot "${pfx}.plot" "$@" >"${pfx}.log" 2>&1
  dp=$(grep "XB holdout level=" "${pfx}.log" | sed -E 's/.*recon_br_mean=([0-9.]+) recon_br_p95=([0-9.]+).*/\1 \/ \2/')
  ref_sig=$(./data-local/inverse/iso_quality "${pfx}.plot" | awk '$2=="REF"{print $3":"$7":"$8}')
  base_plot="$OUT/${name}_h${lvl}_base.plot"
  if [ -f "$base_plot" ] && [ "$tag" != "base" ]; then
    base_sig=$(./data-local/inverse/iso_quality "$base_plot" | awk '$2=="REF"{print $3":"$7":"$8}')
    if [ "$ref_sig" != "$base_sig" ]; then
      echo "FATAL: REF mismatch on ${name}_h${lvl}: $ref_sig != $base_sig" >&2
      exit 1
    fi
  fi
  iq=$(./data-local/inverse/iso_quality --ref-bbox "${pfx}.plot" | awk '$2=="RECON"{printf "T10=%s T3=%s spk=%s wigR=%s %s", $3, $7, $5, $13, $15}')
  printf "%-14s %-8s %-18s %s\n" "${name}_h${lvl}" "$tag" "$dp" "$iq"
done
