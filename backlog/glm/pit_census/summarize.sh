#!/usr/bin/env bash
# Distil the corpus .out files into summary tables consumed by REPORT.md:
#   census/summary.md  — one block per chart+surface (full lines);
#   census/summary.tsv — one row per chart+surface: minima buckets, strip stats, rungsit split,
#                        per-truth holdout means, worst X/S cluster excess.
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 2

R=backlog/glm/pit_census/runs
out=backlog/glm/pit_census/census/summary.md
tsv=backlog/glm/pit_census/census/summary.tsv
{
  echo "# Pit/overdeep census summary (clean baseline $(git rev-parse --short HEAD))"
  echo
  for f in "$R"/corpus/*.out "$R"/sens/*.out; do
    [ -e "$f" ] || continue
    b=$(basename "$f" .out)
    chart=${b%%.*}; rest=${b#*.}; surface=${rest%%.*}
    echo "## $chart / $surface"
    grep -E '^(BUILD|MINIMA|MINEVID|STRIPCAL|STRIP |RUNGSIT|STRIPLATTICE|HOLDOUT|XCLUSTERS|XCLUSTER rank=0|SCLUSTERS|SCLUSTER rank=0)' "$f" | sed 's/^/- /'
    echo
  done
  for f in "$R"/corpus/*.out; do
    b=$(basename "$f" .out)
    case "$b" in
      US5BALAD*|US5BALAE*|US5BALAF*|trench_80*|enc_us5ny1cm_sub*) ;;
      *) continue ;;
    esac
    chart=${b%%.*}; surface=${b##*.}
    echo "## $chart / $surface (channel, no truth pair)"
    grep -E '^(MINIMA|STRIPCAL|STRIP |RUNGSIT|SCLUSTER rank=0)' "$f" | sed 's/^/- /'
    echo
  done
} > "$out"

{
  echo -e "chart\tsurface\tinserted\tminima\tmin_ring\tmin_snd\tmin_neither\tthreshold\tstrip_n\tstrip_p99\tstrip_max\tstrip_over\tsits\tsit_justified\tsit_near_snd\tsit_unexplained\tholdouts"
  for f in "$R"/corpus/*.out; do
    b=$(basename "$f" .out)
    chart=${b%%.*}; surface=${b##*.}
    minima=$(grep '^MINIMA' "$f" | sed -E 's/.*inserted=([0-9]+).*minima=([0-9]+) ring=([0-9]+) snd=([0-9]+) neither=([0-9]+).*/\1\t\2\t\3\t\4\t\5/')
    cal=$(grep '^STRIPCAL' "$f" | sed -E 's/.*p99=([0-9.-]+) .*/\1/')
    strip=$(grep '^STRIP ' "$f" | sed -E 's/.*n=([0-9]+) p50=[0-9.-]+ p90=[0-9.-]+ p99=([0-9.-]+) max=([0-9.-]+) overThreshold=([0-9]+)/\1\t\2\t\3\t\4/')
    rung=$(grep '^RUNGSIT' "$f" | sed -E 's/^RUNGSIT sits=([0-9]+) stripJustified=([0-9]+) nearSounding=([0-9]+) unexplained=([0-9]+)/\1\t\2\t\3\t\4/')
    holds=$(grep '^HOLDOUT' "$f" | awk -F'[= ]' '{printf "%s meanAbs=%.2f max=%.2f over10=%s; ", $3, $11, $15, $19}')
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$chart" "$surface" "$minima" "$cal" "$strip" "$rung" "$holds"
  done
} > "$tsv"
echo "written $out and $tsv"
