#!/usr/bin/env bash
# Lane E (after lane D1): the naive tripwire column. The first attempt (lane C) ran without LL_VARIANT, so its
# "nv" records were a second copy of d25 — kept here only as the reproducibility check (byte-identical records).
cd "$(git rev-parse --show-toplevel)" || exit 2
while ! grep -q '^END' diag/q2/laneD1.status 2>/dev/null; do sleep 5; done
rm -f diag/q3/nv.status
LL_VARIANT=naive bash backlog/glm/hinge_study/scripts/corpus.sh nv 2500
echo "END laneE $(date +%H:%M:%S)" >> diag/q3/laneE.status
