#!/usr/bin/env bash
# Lane G (after lane F): debug ctest through the launcher, for the uncommitted --iso-lines change.
cd "$(git rev-parse --show-toplevel)" || exit 2
while ! grep -q '^END' diag/q3/laneF.status 2>/dev/null; do sleep 3; done
bash backlog/glm/hinge_study/scripts/build_test.sh ctest iso_lines > diag/q3/laneG.status 2>&1
echo "END laneG $(date +%H:%M:%S) rc=$?" >> diag/q3/laneG.status
