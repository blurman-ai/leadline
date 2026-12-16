#!/usr/bin/env bash
# Check depth inside a sloping face and missing depth outside the TIN.
set -euo pipefail
cd "$(dirname "$0")/../../.."
bin="${1:-build/debug/regions_bench}"
chart="tests/fixtures/synthetic/regions/pit_in_shelf.chart"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

"$bin" --chart "$chart" --out "$out" --nx 1 --ny 1 --x0 510 --y0 500
awk -F '\t' '
NR == 1 { header_ok = ($5 == "z_p1") }
NR == 2 {
  printf "P1 depth at (510, 500): %s m (expected 13.53069 m)\n", $5
  error = $5 - 13.53069
  depth_ok = ($3 == 510 && $4 == 500 && error >= -0.00001 && error <= 0.00001)
}
END { exit !(NR == 2 && header_ok && depth_ok) }
' "$out"

"$bin" --chart "$chart" --out "$out" --nx 1 --ny 1 --x0 -100 --y0 -100
awk -F '\t' '
NR == 2 {
  printf "P1 depth outside TIN: %s (expected nan)\n", $5
  missing = ($3 == -100 && $4 == -100 && $5 == "nan")
}
END { exit !(NR == 2 && missing) }
' "$out"
