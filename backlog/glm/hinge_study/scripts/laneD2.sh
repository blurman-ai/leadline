#!/usr/bin/env bash
# Lane D2 (after lane C): the kink-rule rows that the interim report marks as run on the draft binary, re-run on
# the committed one at the product default of 250 iterations; and default nodes with tensionScale 10 at the real
# 250 iterations (is the candidate converged where the product default is?).
cd "$(git rev-parse --show-toplevel)" || exit 2
while ! grep -q '^END' diag/q3/laneC.status 2>/dev/null; do sleep 5; done
export LL_DIAG=1
L=backlog/glm/hinge_study/run_capped.sh
B=./build/release/crossband_bench
C=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart --variant canonical
   --densify-max-depth 0 --holdout 0)
D=(--sched-budget 200000 --sched-spacing-width 0.05 --tension-scale 10 --tension-contour-kink-hinges)
run() { # name extra...
  local n=$1; shift
  bash $L -m 4096 -t 1500 -n "probe/$n" -- $B "${C[@]}" --holdout-records "diag/q1/${n}_rec.tsv" "$@"
  echo "$n rc=$? $(grep -o 'hinge-rel [0-9]*' "backlog/glm/hinge_study/runs/probe/$n.log" | head -1) $(grep -E '^DIAG pcg' "backlog/glm/hinge_study/runs/probe/$n.log" | grep -o 'rN/b=.*' | cut -d= -f2 | tr '\n' ' ')" >> diag/q2/laneD2.status
}
run k1_default_ts10_it250 --tension-scale 10
run k2_kink_c_it250 "${D[@]}"
run k3_kink_c_r03_it250 "${D[@]}" --tension-contour-kink-ratio 0.3
run k4_kink_c_r07_it250 "${D[@]}" --tension-contour-kink-ratio 0.7
run k5_kink_c_r10_it250 "${D[@]}" --tension-contour-kink-ratio 1.0
run k6_kink_c_fc16_it250 "${D[@]}" --tension-fc-normal 16
echo "END laneD2 $(date +%H:%M:%S)" >> diag/q2/laneD2.status
