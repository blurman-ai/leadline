#!/usr/bin/env bash
# Q1 convergence control: does a hinge-release effect measured at the default 250 PCG iterations survive a
# better-converged solve? Dense GR4 -> GR5V6K03, tensionScale 10, hidden 100 m isobath (o0_control frame).
# At most two heavy jobs at a time. Records diag/q1/<name>_rec.tsv, logs runs/probe/<name>.log.
cd "$(git rev-parse --show-toplevel)" || exit 2
RUNS=backlog/glm/hinge_study/runs/probe
ST=diag/q1/batch8.status
B=./build/release/crossband_bench
COMMON=(--coarse data-local/crossband_typed/GR4APP12.chart --truth data-local/crossband_typed/GR5V6K03.chart
        --variant canonical --densify-max-depth 0 --holdout 0 --sched-budget 200000 --sched-spacing-width 0.05
        --tension-scale 10)
launch() { # name, pcg iterations, release file (or '-'), extra flag (or '-')
  local name=$1 it=$2 rel=$3 flag=$4
  [ -n "$rel" ] && [ "$rel" != "-" ] && export LL_HINGE_RELEASE=$rel || unset LL_HINGE_RELEASE
  local extra=()
  [ "$flag" != "-" ] && extra+=("$flag")
  bash backlog/glm/hinge_study/run_capped.sh -m 4096 -t 1200 -n probe/$name -- \
    $B "${COMMON[@]}" --holdout-records "diag/q1/${name}_rec.tsv" --tension-pcg "$it" "${extra[@]}"
  local rc=$?
  echo "$name rc=$rc $(grep -E '^DIAG pcg' "$RUNS/$name.log") $(grep '^TIME wall=' "$RUNS/$name.log")" >> "$ST"
}
echo "START $(date +%H:%M:%S)" > "$ST"
# two lanes, three runs each
( launch v1_all_it1000 1000 diag/q1/o3_all.tsv -; launch v3_kink_it1000 1000 - --tension-contour-kink-hinges
  launch v5_rings_it2500 2500 diag/q1/p1_k0_only.tsv - ) &
( launch v2_all_it2500 2500 diag/q1/o3_all.tsv -; launch v4_kink_it2500 2500 - --tension-contour-kink-hinges
  launch v6_rings_it1000 1000 diag/q1/p1_k0_only.tsv - ) &
wait
echo "END $(date +%H:%M:%S)" >> "$ST"
cat "$ST"
