#!/usr/bin/env bash
# Incremental release + debug build (-j2 each, sequential) and the debug ctest through the task launcher.
# Usage: build_test.sh [ctest|noctest] [name]   — prints a compact summary; exit code = first failure.
set -uo pipefail
cd "$(git rev-parse --show-toplevel)" || exit 2
do_ctest=${1:-ctest}; name=${2:-cycle}
for cfg in release debug; do
  if ! cmake --build "build/$cfg" -j2 > "diag/q1/build_$cfg.log" 2>&1; then
    echo "BUILD $cfg FAILED"; grep -n -E ' error:|Error|FAILED' "diag/q1/build_$cfg.log" | head -12; exit 1
  fi
done
echo "BUILD ok (release, debug)"
[ "$do_ctest" = noctest ] && exit 0
bash backlog/glm/hinge_study/run_capped.sh -m 2048 -t 3600 -n "ctest/$name" -- sh -c 'cd build/debug && ctest -j1 --output-on-failure' > "diag/q1/ctest_$name.status" 2>&1
rc=$?
grep -E 'test\(s\),|tests passed' "backlog/glm/hinge_study/runs/ctest/$name.out" | tr '\n' ' '; echo
grep -E '\[ FAIL \]|^\s+FAIL ' "backlog/glm/hinge_study/runs/ctest/$name.out" | cut -c1-200 | head -12
exit $rc
