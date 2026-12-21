#!/usr/bin/env bash
# Signature check over a range of commits (scripts/hooks/agent-signature.sh).
#   from pre-push:  reads git's "<local ref> <local sha> <remote ref> <remote sha>" lines on stdin
#   by hand:        scripts/hooks/check-pushed-signatures.sh <base> [<head>]
# Only commits not yet on the remote are checked; history already pushed is not rewritten.
set -uo pipefail
cd "$(git rev-parse --show-toplevel)"
. scripts/hooks/agent-signature.sh

zero=0000000000000000000000000000000000000000
commits=""
if [ $# -ge 1 ]; then
  commits="$(git rev-list --no-merges "$1..${2:-HEAD}")"
else
  while read -r _lref lsha _rref rsha; do
    [ -n "${lsha:-}" ] || continue
    [ "$lsha" = "$zero" ] && continue # branch deletion
    if [ "$rsha" = "$zero" ]; then
      commits="$commits $(git rev-list --no-merges "$lsha" --not --remotes)"
    else
      commits="$commits $(git rev-list --no-merges "$rsha..$lsha")"
    fi
  done
fi

tmp="$(mktemp)"
trap 'rm -f "$tmp"' EXIT
bad=0
for sha in $commits; do
  git log -1 --format=%B "$sha" > "$tmp"
  if ! why="$(agent_signature_problem "$tmp")"; then
    printf '  %s %s\n      %s\n' "$(git rev-parse --short "$sha")" "$(git log -1 --format=%s "$sha")" "$why" >&2
    bad=1
  fi
done
if [ "$bad" -ne 0 ]; then
  cat >&2 <<'MSG'

  ✗ Push refused: the commits above have no valid agent signature (scripts/hooks/agent-signature.sh).
  Fix the messages before pushing:
    git commit --amend            the last commit: add Co-Authored-By: <tool and model> <address>
    git rebase -i <base>          several commits: reword

MSG
  exit 1
fi
exit 0
