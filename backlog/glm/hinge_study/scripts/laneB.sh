#!/usr/bin/env bash
# (1) Which switch aborts on AU439145__AU5CPT01 (the d10 corpus cell exited 134: crossing constraints)?
#     (2) Do the two hinge-release configurations that reached zone B <= 75 m at the default 250 PCG iterations
#     keep it at 5000 iterations: contour vertices within 2 km, and the global hinge-off with FC 16?
cd "$(git rev-parse --show-toplevel)" || exit 2
L=backlog/glm/hinge_study/run_capped.sh
export LL_DIAG=1
A=(--coarse data-local/crossband_typed/AU439145.chart --truth data-local/crossband_typed/AU5CPT01.chart --variant canonical
   --densify-max-depth 0 --holdout 0)
for spec in "a1_au_ts25_it250|2.5|250" "a2_au_ts10_it250|10|250" "a3_au_ts25_it2500|2.5|2500" "a4_au_ts10_it2500|10|2500"; do
  IFS='|' read -r n ts it <<< "$spec"
  bash $L -m 4096 -t 900 -n "q3/$n" -- ./build/release/crossband_bench "${A[@]}" --tension-scale "$ts" --tension-pcg "$it" \
    --holdout-records "diag/q3/$n.rec.tsv"
  echo "$n rc=$? $(grep -E 'what\(\)|crossing constraints|^DIAG pcg|^TIME wall=' "backlog/glm/hinge_study/runs/q3/$n.log" | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q3/laneB.status
done
G=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart --variant canonical
   --densify-max-depth 0 --holdout 0 --sched-budget 200000 --sched-spacing-width 0.05 --tension-scale 10 --tension-pcg 5000)
LL_HINGE_RELEASE=diag/q1/o5_contours_R2.tsv bash $L -m 4096 -t 1500 -n probe/y1_contours_R2_it5000 -- \
  ./build/release/crossband_bench "${G[@]}" --holdout-records diag/q1/y1_contours_R2_it5000_rec.tsv
echo "y1_contours_R2_it5000 rc=$? $(grep -E '^DIAG pcg|^TIME wall=' backlog/glm/hinge_study/runs/probe/y1_contours_R2_it5000.log | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q3/laneB.status
LL_HINGE_RELEASE=diag/q1/o3_all.tsv bash $L -m 4096 -t 1500 -n probe/y2_all_fc16_it5000 -- \
  ./build/release/crossband_bench "${G[@]}" --tension-fc-normal 16 --holdout-records diag/q1/y2_all_fc16_it5000_rec.tsv
echo "y2_all_fc16_it5000 rc=$? $(grep -E '^DIAG pcg|^TIME wall=' backlog/glm/hinge_study/runs/probe/y2_all_fc16_it5000.log | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q3/laneB.status
echo "END laneB $(date +%H:%M:%S)" >> diag/q3/laneB.status
