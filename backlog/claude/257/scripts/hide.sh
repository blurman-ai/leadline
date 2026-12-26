# args: OUT DIR charts... NEW is the directory of the release build.
OUT=$1; D=$2; shift 2; mkdir -p $OUT; cp -n $NEW/confidence_probe $OUT/probe
F="${FOLDS:-0 1 2 3 4 5 6 7}"
for c in "$@"; do for f in $F; do echo "$c $f"; done; done | systemd-run --user --scope -q -p MemoryMax=6G -p MemorySwapMax=0 xargs -P 5 -L 1 bash -c "timeout ${T:-120} $OUT/probe --chart $D/\$0.chart --hide 8 --fold \$1 > $OUT/\$0.\$1.txt 2>/dev/null || { echo FAIL \$0 \$1; mv $OUT/\$0.\$1.txt $OUT/\$0.\$1.bad; }"
