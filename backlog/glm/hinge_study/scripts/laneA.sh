#!/usr/bin/env bash
# Q4 second tripwire pair (GR3CFQQK) in both hidden-isobath and truth-isobath measures, plus two GR4 controls:
# is --sched-profile only a PCG init (same nodes, 5000 iterations), and the kink rule at 5000 iterations.
cd "$(git rev-parse --show-toplevel)" || exit 2
export LL_DIAG=1
L=backlog/glm/hinge_study/run_capped.sh
for t in GR5QQK08 GR5QQK01; do for v in canonical naive; do
  n="g_${t}_${v}"
  [ "$v" = canonical ] && extra=(--tension-pcg 2500) || extra=()
  bash $L -m 4096 -t 1500 -n "q4/$n" -- ./build/release/crossband_bench \
    --coarse data-local/crossband_typed/GR3CFQQK.chart --truth "data-local/crossband_typed/${t}.chart" \
    --variant "$v" --densify-max-depth 0 --holdout 0 --holdout-records "diag/q4/${n}_rec.tsv" \
    --iso-records "diag/q4/${n}_iso.tsv" --iso-lines "diag/q4/${n}_lines.tsv" "${extra[@]}"
  echo "$n rc=$? $(grep -E '^DIAG pcg|^XB holdout_iso|^TIME wall=' "backlog/glm/hinge_study/runs/q4/$n.log" | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q4/laneA.status
done; done
D=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart --variant canonical
   --densify-max-depth 0 --holdout 0 --sched-budget 200000 --sched-spacing-width 0.05 --tension-scale 10 --tension-pcg 5000)
bash $L -m 4096 -t 1500 -n probe/x1_dense_ts10_it5000_noprofile -- ./build/release/crossband_bench "${D[@]}" \
  --no-sched-profile --holdout-records diag/q1/x1_noprofile_it5000_rec.tsv
echo "x1_noprofile rc=$? $(grep -E '^DIAG pcg|^TIME wall=' backlog/glm/hinge_study/runs/probe/x1_dense_ts10_it5000_noprofile.log | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q4/laneA.status
bash $L -m 4096 -t 1500 -n probe/x2_dense_ts10_kink_it5000 -- ./build/release/crossband_bench "${D[@]}" \
  --tension-contour-kink-hinges --holdout-records diag/q1/x2_kink_it5000_rec.tsv
echo "x2_kink rc=$? $(grep -E '^DIAG pcg|^TIME wall=' backlog/glm/hinge_study/runs/probe/x2_dense_ts10_kink_it5000.log | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q4/laneA.status
echo "END laneA $(date +%H:%M:%S)" >> diag/q4/laneA.status
