#!/usr/bin/env bash
# The demo film from a chart, in one command: export by the engine -> geometry -> frames -> film.
# usage: tools/demo/build.sh CHART OUTDIR [STYLE] [FPS]
#   needs: build/release/demo_export (LEADLINE_BUILD_LABS=ON), uv, blender 5, ffmpeg with drawtext, a GPU
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
chart=$1 out=$2 style=${3:-dark} fps=${4:-30}
cell=$(basename "$chart" .chart)
start=${START:-"10 1469"} # where the river enters US5VA1WE; the waves run from here
font=${FONT:-/usr/share/fonts/truetype/lato/Lato-Medium.ttf}
frames=$out/frames_$style
mkdir -p "$out"
[ -n "${KEEP_FRAMES:-}" ] || rm -rf "$frames"

"$root/build/release/demo_export" "$chart" "$out/$cell.txt" | tee "$out/$cell.log"
# shellcheck disable=SC2086
uv run -q --with numpy==2.4.1 --with scipy==1.18.1 --with shapely==2.2.0 \
  python "$here/prep.py" "$chart" "$out/$cell.txt" "$out/$cell.npz" $start

last=$((18 * fps))
# one process: two of them only fight for the video memory; the distribution Blender must see the system Python
PATH=/usr/bin:/bin FPS=$fps blender -b -P "$here/render.py" -- "$out/$cell.npz" "$frames" "$style" "0:$last" \
  "${SAMPLES:-64}" >"$out/render_$style.log" 2>&1
[ "$(ls "$frames" | wc -l)" = "$last" ] || { echo "frames are missing, see $out/render_$style.log" >&2; exit 1; }

# numbers of the last caption come from the engine's own log
was=$(sed -n 's/^naive .*all_levels \([0-9]*\).*/\1/p' "$out/$cell.log")
now=$(sed -n 's/^on .*all_levels \([0-9]*\).*/\1/p' "$out/$cell.log")
filter=
say() { # from, to, size, x, y, text
  local a="min(1,max(0,min((t-$1)/0.4,($2-t)/0.4)))"
  filter+="${filter:+,}drawtext=fontfile=$font:fontsize=$3:fontcolor=$ink:alpha='$a':x=$4:y=$5:text='$6'"
}
title() { # from, to, up to three lines
  local from=$1 to=$2 y=410 line
  shift 2
  for line; do say "$from" "$to" 44 1330 "$y" "$line" && y=$((y + 58)); done
}
note() { say "$1" 19 23 w-tw-60 "h-$2" "$3"; }
ink=0xF2F5F7
[ "$style" = clean ] && ink=0x14181C
title 0.3 3.2 "A nautical chart." "This is all we know."
title 3.4 5.6 "The same lines and" "soundings at their depth."
title 6.0 10.7 "Plain triangulation joins" "bank to bank." "The river is dammed."
title 11.1 14.4 "The engine lays a bed" "along the channel." "Charted points do not move."
title 14.8 19 "Edges from bank to bank" "on this chart\: $was → $now"
note 3.4 156 "Vertical scale × 10"
note -1 124 "Data\: NOAA ENC $cell"
note -1 92 "Not for navigation"
note -1 60 "Code written with AI agents"
ffmpeg -y -loglevel error -framerate "$fps" -i "$frames/%04d.png" -vf "$filter,format=yuv420p" \
  -c:v libx264 -preset slow -crf 16 -movflags +faststart "$out/film_${cell}_$style.mp4"
ffmpeg -y -loglevel error -i "$out/film_${cell}_$style.mp4" -vf "fps=8/9,scale=640:-1,tile=4x4:padding=6" -frames:v 1 \
  "$out/contact_${cell}_$style.png"
ls -la "$out"/film_* "$out"/contact_*
