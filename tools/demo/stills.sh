#!/usr/bin/env bash
# Pairs of stills, plain triangulation and product. usage: stills.sh OUTDIR SAMPLES PLACE:CELL:NAME...   (exports in $SITES/PLACE/run, cameras in stills/PLACE.json)
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); out=$1 spp=$2; shift 2; mkdir -p "$out"
font=/usr/share/fonts/truetype/lato/Lato-Medium.ttf
for p; do IFS=: read -r place cell name <<<"$p"
  v=$(sed -E 's/.*"vscale": *([0-9.]+).*/\1/' "$here/stills/$place.json")
  for s in naive on; do
    PATH=/usr/bin:/bin blender -b -P "$here/render_still.py" -- "$SITES/$place/run/export.txt" $s "$out/raw_${place}_$s.png" "$here/stills/$place.json" 100 "$spp" </dev/null >"$out/$place.$s.log" 2>&1
    t="Plain triangulation"; [ $s = on ] && t="Leadline"
    d="fontfile=$font:fontcolor=0xF2F5F7"
    ffmpeg -nostdin -y -loglevel error -i "$out/raw_${place}_$s.png" -vf "drawtext=$d:fontsize=40:x=60:y=50:text='$name',drawtext=$d:fontsize=30:x=60:y=104:text='$t',drawtext=$d:fontsize=22:x=60:y=h-64:text='Vertical scale × $v   ·   Data\: NOAA ENC $cell   ·   Not for navigation'" "$out/${place}_$s.png"
    echo "$place $s $(date +%T)"
  done
done
