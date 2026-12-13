#!/usr/bin/env bash
# Q1 convergence control, part 2: where do the hinge-off and rings solves go past 2500 PCG iterations, and is the
# control converged by then? Dense GR4 -> GR5V6K03, tensionScale 10 unless the name says ts25.
cd "$(git rev-parse --show-toplevel)" || exit 2
RUNS=backlog/glm/hinge_study/runs/probe
ST=diag/q1/batch9.status
B=./build/release/crossband_bench
COMMON=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart
        --variant canonical --densify-max-depth 0 --holdout 0 --sched-budget 200000 --sched-spacing-width 0.05)
launch() { # name, pcg iterations, tension scale, release file (or '-')
  local name=$1 it=$2 ts=$3 rel=$4
  export LL_DIAG=1 # DIAG pcg residual line
  if [ "$rel" != "-" ]; then export LL_HINGE_RELEASE=$rel; else unset LL_HINGE_RELEASE; fi
  bash backlog/glm/hinge_study/run_capped.sh -m 4096 -t 1500 -n probe/$name -- \
    $B "${COMMON[@]}" --holdout-records "diag/q1/${name}_rec.tsv" --tension-scale "$ts" --tension-pcg "$it"
  echo "$name rc=$? $(grep -E '^DIAG pcg' "$RUNS/$name.log") $(grep '^TIME wall=' "$RUNS/$name.log")" >> "$ST"
}
echo "START $(date +%H:%M:%S)" > "$ST"
( launch w1_all_it5000 5000 10 diag/q1/o3_all.tsv; launch w3_control_it5000 5000 10 -; launch w5_ts25_control_it5000 5000 2.5 - ) &
( launch w2_all_it10000 10000 10 diag/q1/o3_all.tsv; launch w4_rings_it5000 5000 10 diag/q1/p1_k0_only.tsv ) &
wait
echo "END $(date +%H:%M:%S)" >> "$ST"
cat "$ST"
