#!/bin/bash
# stream one MarineCadastre AIS zip, keep only rows inside the two wide boxes; nothing raw stays on disk
set -o pipefail
T=${AIS_RAW:?}; f=$1; y=${f:4:4}; o=$T/f_${f%.zip}.csv
[ -f $o ] && exit 0
curl -sf --retry 4 -A Mozilla/5.0 https://coast.noaa.gov/htdata/CMSP/AISDataHandler/$y/$f | funzip | tr -d "\r" | awk -F, 'NR==1 || ($3>58.15 && $3<58.75 && $4>-135.25 && $4<-134.45) || ($3>55.35 && $3<55.75 && $4>-131.15 && $4<-130.45)' > $o.part && mv $o.part $o && echo "$f ok $(wc -l < $o)" || echo "$f FAIL"
