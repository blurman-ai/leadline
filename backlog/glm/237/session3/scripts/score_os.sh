#!/bin/bash
# Score a candidate on the spec-consistent open/closed synthetic sets. Usage: score_os.sh <cand> <tag>
cd "$(dirname "$0")/.."
C="$1"; T="$2"
for s in F21/axis_controls_open_os S237/limit_controls_os F21/limit_controls2_os F21/limit_controls3 F21/limit_controls4 F21/limit_controls5 F21/limit_controls6 F21/limit_controls7 F21/limit_controls8 S236/closed_controls_os S237/closed2_os S237/closed3_os; do
  python3 S236/axis_score.py --classifier $C --mode controls --controls $s --tag x_$T --out /tmp 2>&1 | grep -E "cells=" | while read n k c1 c2 a1 a2 iou rest; do
    cov=$(echo "$rest" | grep -oE "ax[0-9]:cov=[0-9.]+" | sed "s/.*=//" | sort -n | head -1)
    if [ "$k" = channel ]; then v=${iou#IoU=}; ok=$(python3 -c "print(\"ok\" if float(\"$v\" if \"$v\"!=\"nan\" else 0)>=0.4 and float(\"${cov:-0}\")>=0.8 else \"FAIL\")"); else ok=$([ "$c2" = 0 ] && [ "$a2" = 0 ] && echo ok || echo FAIL); fi
    echo "$ok $(basename $s) $n $k cells=$c2 axes=$a2 $iou mincov=${cov:-na}"
  done
done
