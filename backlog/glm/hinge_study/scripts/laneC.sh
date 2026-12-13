#!/usr/bin/env bash
# Lane C, default nodes, one heavy job at a time. Waits for the d10 lane (two heavy jobs at most).
# d25 = current defaults (tensionScale 2.5); nv = naive tripwire; dnp / d10np = geometry-only allocation control
# (--no-sched-profile: proposal heights are the coarse P1, so the benefit no longer comes from the strip profile).
# Then two scheduler journals on GR4 (LL_SCHED_DIAG) for Q2: what reaches zone B with and without the profile.
cd "$(git rev-parse --show-toplevel)" || exit 2
while ! grep -q '^END' diag/q3/d10.status 2>/dev/null; do sleep 5; done
bash backlog/glm/hinge_study/scripts/corpus.sh d25 2500
bash backlog/glm/hinge_study/scripts/corpus.sh nv 2500
bash backlog/glm/hinge_study/scripts/corpus.sh dnp 2500 --no-sched-profile
bash backlog/glm/hinge_study/scripts/corpus.sh d10np 2500 --tension-scale 10 --no-sched-profile
export LL_DIAG=1
L=backlog/glm/hinge_study/run_capped.sh
G=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart --variant canonical
   --densify-max-depth 0 --holdout 0 --tension-pcg 2500)
LL_SCHED_DIAG=diag/q3/sched_base bash $L -m 4096 -t 900 -n q3/sched_base -- ./build/release/crossband_bench "${G[@]}" \
  --holdout-records diag/q3/sched_base.rec.tsv
echo "sched_base rc=$?" >> diag/q3/laneC.status
LL_SCHED_DIAG=diag/q3/sched_np bash $L -m 4096 -t 900 -n q3/sched_np -- ./build/release/crossband_bench "${G[@]}" \
  --no-sched-profile --holdout-records diag/q3/sched_np.rec.tsv
echo "sched_np rc=$?" >> diag/q3/laneC.status
bash $L -m 4096 -t 900 -n probe/kink_default_it2500 -- ./build/release/crossband_bench "${G[@]}" \
  --tension-contour-kink-hinges --holdout-records diag/q1/kink_default_it2500_rec.tsv
echo "kink_default_it2500 rc=$? $(grep -E '^DIAG pcg' backlog/glm/hinge_study/runs/probe/kink_default_it2500.log | sed 's/DIAG pcg iters=[0-9]* //' | tr '\n' ' ')" >> diag/q3/laneC.status
echo "END laneC $(date +%H:%M:%S)" >> diag/q3/laneC.status
