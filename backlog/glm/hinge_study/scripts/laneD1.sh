#!/usr/bin/env bash
# Lane D1 (after the z10 lane): the zone-B section s40 at convergence, for the cartographer's eye.
# X1 Y1 X2 Y2 are the s40 line of the 2026-12-12 study extended by 300 m at both ends. --holdout-section writes
# the holdout surface (hidden 100 m rung) along the line; T0 is the full-chart P1 surface (the local "truth").
cd "$(git rev-parse --show-toplevel)" || exit 2
while ! grep -q '^END' diag/q3/z10.status 2>/dev/null; do sleep 5; done
export LL_DIAG=1
L=backlog/glm/hinge_study/run_capped.sh
B=./build/release/crossband_bench
C=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart --densify-max-depth 0)
S=(--section 34735.3 41417.2 36921.7 41510.8)
run() { # name variant extra...
  local n=$1 v=$2; shift 2
  bash $L -m 4096 -t 1500 -n "q2/$n" -- $B "${C[@]}" --variant "$v" "${S[@]}" diag/q2/${n}_full.tsv \
    --holdout-section "diag/q2/${n}_holdout.tsv" --holdout-records "diag/q2/${n}_rec.tsv" "$@"
  echo "$n rc=$? $(grep -E '^DIAG pcg|^TIME wall=' "backlog/glm/hinge_study/runs/q2/$n.log" | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q2/laneD1.status
}
run T0_full_p1 naive --holdout 0
run S0_default_ts25 canonical --holdout 0
run S1_default_ts10 canonical --holdout 0 --tension-scale 10 --tension-pcg 2500
run S2_dense_ts10_it5000 canonical --holdout 0 --tension-scale 10 --tension-pcg 5000 --sched-budget 200000 --sched-spacing-width 0.05
export LL_HINGE_RELEASE=diag/q1/o3_all.tsv
run S3_dense_ts10_all_fc16_it5000 canonical --holdout 0 --tension-scale 10 --tension-pcg 5000 \
  --tension-fc-normal 16 --sched-budget 200000 --sched-spacing-width 0.05
unset LL_HINGE_RELEASE
run S4_dense_ts25_it5000 canonical --holdout 0 --tension-scale 2.5 --tension-pcg 5000 --sched-budget 200000 --sched-spacing-width 0.05
echo "END laneD1 $(date +%H:%M:%S)" >> diag/q2/laneD1.status
