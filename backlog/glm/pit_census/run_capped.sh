#!/usr/bin/env bash
# Capped, logged launcher of the pit/overdeep census night run (IDLE_TASK rules; sibling of
# backlog/glm/flat_floors/run_capped.sh with the RUNS path moved to this study).
#
# Every heavy binary of this study (crossband_bench, pit_census, ctest, patched controls) runs
# through this script and nothing else:
#
#   bash backlog/glm/pit_census/run_capped.sh [-m CAP_MB] [-t TIMEOUT_S] [-n NAME] [--] CMD [ARGS...]
#
#   -m CAP_MB    virtual-memory cap in MB    (default 6144 = 6 GB; pass 2048 for ctest)
#   -t TIMEOUT_S wall-clock timeout, seconds (default 1800)
#   -n NAME      log stem under runs/        (default run-<YYYYmmdd-HHMMSS>-<pid>; may contain directories)
#
# CMD runs with the repository root as its working directory. The script refuses to start if the cap
# did not apply. Disk-first: CMD stdout -> runs/<NAME>.out, stderr -> runs/<NAME>.log (first line
# `# CMD ...`, last line `TIME wall=... rss=...`); a failed run also leaves runs/<NAME>.status with
# its exit code (124 = timeout). The script's exit code is CMD's.
set -uo pipefail

cd "$(dirname "$0")/../../.." || exit 2

CAP_MB=6144
TIMEOUT_S=1800
NAME=""
while getopts ":m:t:n:h" opt; do
  case $opt in
    m) CAP_MB=$OPTARG ;;
    t) TIMEOUT_S=$OPTARG ;;
    n) NAME=$OPTARG ;;
    h) sed -n '2,20p' "$0"; exit 0 ;;
    \?) echo "run_capped: unknown option: -$OPTARG" >&2; exit 2 ;;
    :) echo "run_capped: missing value for: -$OPTARG" >&2; exit 2 ;;
  esac
done
shift $((OPTIND - 1))
if [ "$#" -eq 0 ]; then
  echo "usage: run_capped.sh [-m CAP_MB] [-t TIMEOUT_S] [-n NAME] -- CMD [ARGS...]" >&2
  exit 2
fi

RUNS=backlog/glm/pit_census/runs
[ -n "$NAME" ] || NAME="run-$(date +%Y%m%d-%H%M%S)-$$"
LOG="$RUNS/$NAME.log"
OUT="$RUNS/$NAME.out"
mkdir -p "$(dirname "$LOG")" || exit 2
rm -f "$RUNS/$NAME.status"

LIMIT_KB=$((CAP_MB * 1024))
{
  echo "# CMD (cwd=$PWD, cap=${CAP_MB}MB, timeout=${TIMEOUT_S}s): $*" >&2
  (
    ulimit -v "$LIMIT_KB" 2>/dev/null
    now=$(ulimit -v)
    if [ "$now" = "unlimited" ] || [ "$now" -gt "$LIMIT_KB" ]; then
      echo "REFUSE: memory cap not applied (limit=$now)" >&2
      exit 97
    fi
    # setarch -R (ADDR_NO_RANDOMIZE): the surface pipeline has an address-dependent ordering history
    # (DEFECT_ASLR.md). Disable ASLR for every measured run so all cells of this study are comparable.
    exec setarch -R /usr/bin/time -f "TIME wall=%e rss=%M" timeout "$TIMEOUT_S" "$@"
  )
} >"$OUT" 2>"$LOG"
rc=$?

if [ "$rc" -eq 0 ]; then
  echo "OK   $NAME $(grep '^TIME wall=' "$LOG")"
else
  echo "$rc" >"$RUNS/$NAME.status"
  {
    echo "FAIL $NAME rc=$rc $(grep '^TIME wall=' "$LOG") -- tail of $LOG:"
    tail -n 15 "$LOG"
  } >&2
fi
exit "$rc"
