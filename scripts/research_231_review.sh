#!/usr/bin/env bash
# #231 visual review windows: polyline vs curve. Run from the worktree root.
set -euo pipefail
D=../../data-local/crossband_typed_194
OUT=gates/231
TMP=../../data-local/r231/windows
mkdir -p "$OUT" "$TMP"
# name chart cx cy side_m title
while read -r name chart cx cy side title; do
  [ -z "$name" ] && continue
  h=$(python3 -c "print($side/2)")
  win=$(python3 -c "print('%.1f,%.1f,%.1f,%.1f' % ($cx-$h, $cy-$h, $cx+$h, $cy+$h))")
  ./build_rel/isobath_curve_probe --emit "$D/$chart.chart" "$win" "$TMP/$name.tsv"
  python3 tools/plot_isobath_curves.py "$TMP/$name.tsv" "$OUT/$name.png" "$title"
  echo "$name $(grep -c '^POLY' "$TMP/$name.tsv") poly $(grep -c '^FALLBACK' "$TMP/$name.tsv") fallback"
done <<'EOF'
01_jp44_corners JP44MONC 615.2 26452.5 1600 densest_corners
02_gr4_corners GR4APP12 25991.0 36133.8 1600 densest_corners
03_gr3_corners GR3CFQQK 47756.2 59561.1 1600 densest_corners
04_us3_corners US3EC08M 45987.0 68060.7 4500 densest_corners_coarse
05_no3_bulge NO3B1208 42097.9 214084.8 4000 largest_bulge_130m
06_no5e_corners NO5E1209 200.0 3000.0 500 densest_corners_dense
07_no5e_quay NO5E1209 9066.2 845.1 600 harbour_quay
08_gr5q8_quay GR5QQK08 8809.1 2549.6 600 harbour_quay
09_jp54j_quay JP54NC8J 14682.5 7384.9 800 harbour_quay
10_no5d_quay NO5D1311 21862.4 27795.4 800 harbour_quay
EOF
