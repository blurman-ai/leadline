#!/usr/bin/env bash
# Lane F (after the naive lane): is the default-node solve converged where its residual is not tiny? US3EC08M keeps
# a holdout residual of 1e-2 at 2500 iterations; compare its records at 250, 2500 and 20 000 iterations.
cd "$(git rev-parse --show-toplevel)" || exit 2
while ! grep -q '^END' diag/q3/laneE.status 2>/dev/null; do sleep 5; done
export LL_DIAG=1
L=backlog/glm/hinge_study/run_capped.sh
A=(--coarse data-local/crossband_typed/US3EC08M.chart --truth data-local/crossband_typed/US5BALAF.chart --variant canonical
   --densify-max-depth 0 --holdout 0)
for it in 250 20000; do
  n="u3_default_it$it"
  bash $L -m 4096 -t 1500 -n "probe/$n" -- ./build/release/crossband_bench "${A[@]}" --tension-pcg "$it" \
    --holdout-records "diag/q1/${n}_rec.tsv"
  echo "$n rc=$? $(grep -E '^DIAG pcg' "backlog/glm/hinge_study/runs/probe/$n.log" | grep -o 'rN/b=.*' | cut -d= -f2 | tr '\n' ' ') $(grep '^TIME wall=' "backlog/glm/hinge_study/runs/probe/$n.log")" >> diag/q3/laneF.status
done
echo "END laneF $(date +%H:%M:%S)" >> diag/q3/laneF.status
