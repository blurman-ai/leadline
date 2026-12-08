#!/bin/sh
# Warning-only documentation drift check: STATUS.md and docs/ROADMAP.md should not lag the newest
# src/ commit by more than seven days. Commit timestamps are used because this is a repository-hygiene
# check, not a filesystem-mtime check. The script always exits 0 unless invoked with --strict.
set -u

limit=$((7 * 24 * 60 * 60))
strict=0
if [ "${1:-}" = "--strict" ]; then
  strict=1
fi

root=$(git rev-parse --show-toplevel 2>/dev/null || true)
if [ -z "$root" ]; then
  echo "doc-staleness warning: not inside a git worktree; check skipped"
  exit 0
fi
cd "$root" || exit 0

src_ts=$(git log -1 --format=%ct -- src 2>/dev/null || true)
if [ -z "$src_ts" ]; then
  echo "doc-staleness warning: cannot determine newest src/ commit (shallow or missing history); check skipped"
  exit 0
fi

warn()
{
  file=$1
  message=$2
  if [ "${GITHUB_ACTIONS:-}" = "true" ]; then
    printf '::warning file=%s::%s\n' "$file" "$message"
  else
    printf 'doc-staleness warning: %s: %s\n' "$file" "$message"
  fi
}

stale=0
check_doc()
{
  file=$1
  ts=$(git log -1 --format=%ct -- "$file" 2>/dev/null || true)
  if [ -z "$ts" ]; then
    warn "$file" "cannot determine last commit; shallow or missing history"
    stale=1
    return
  fi
  age=$((src_ts - ts))
  if [ "$age" -gt "$limit" ]; then
    days=$((age / 86400))
    warn "$file" "last committed $days days before the newest src/ commit (limit 7 days)"
    stale=1
  else
    printf 'doc-staleness ok: %s is within 7 days of newest src/ commit\n' "$file"
  fi
}

check_doc STATUS.md
check_doc docs/ROADMAP.md

if [ "$strict" -eq 1 ] && [ "$stale" -ne 0 ]; then
  exit 1
fi
exit 0
