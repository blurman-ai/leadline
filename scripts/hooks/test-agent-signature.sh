#!/usr/bin/env bash
# Control cases for scripts/hooks/agent-signature.sh. Run: scripts/hooks/test-agent-signature.sh
set -u
. "$(dirname "$0")/agent-signature.sh"
tmp="$(mktemp)"
trap 'rm -f "$tmp"' EXIT
fail=0
check() { # <expect ok|bad> <label> <message>
  printf '%b\n' "$3" > "$tmp"
  if agent_signature_problem "$tmp" >/dev/null; then got=ok; else got=bad; fi
  if [ "$got" = "$1" ]; then echo "ok   $2"; else echo "FAIL $2 (got $got)"; fail=1; fi
}
check ok  "claude"            'Fix x (#1)\n\nCo-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>'
check ok  "opencode savant"   'Fix x (#1)\n\nCo-Authored-By: OpenCode SubQ Savant 1.4 <agent@localhost>'
check ok  "deepseek"          'Fix x (#1)\n\nCo-Authored-By: DeepSeek V4 <noreply@deepseek.com>'
check ok  "devin with model"  'Fix x (#1)\n\nCo-Authored-By: Devin (Claude Sonnet 4.5) <158243242+devin-ai-integration[bot]@users.noreply.github.com>'
check ok  "manual"            'Fix x (#1)\n\nAgent-Env: route=manual'
check ok  "merge"             'Merge branch x'
check ok  "git revert"        'Revert "Fix x"\n\nThis reverts commit abcdef1234.'
check ok  "two agents"        'Fix x (#1)\n\nCo-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>\nCo-Authored-By: DeepSeek V4 <noreply@deepseek.com>'
check bad "none"              'Fix x (#1)'
check bad "no address"        'Fix x (#1)\n\nCo-Authored-By: SubQ Savant 1.4'
check bad "no model version"  'Fix x (#1)\n\nCo-Authored-By: Claude Code <noreply@anthropic.com>'
check bad "devin bare"        'Fix x (#1)\n\nCo-Authored-By: Devin <158243242+devin-ai-integration[bot]@users.noreply.github.com>'
check bad "unknown address"   'Fix x (#1)\n\nCo-Authored-By: Savant 1.4 <me@example.com>'
check bad "vendor mismatch"   'Fix x (#1)\n\nCo-Authored-By: DeepSeek V4 <noreply@anthropic.com>'
check bad "one bad of two"    'Fix x (#1)\n\nCo-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>\nCo-Authored-By: Devin'
check bad "revert, no sha"    'Revert "Fix x"'
check bad "only in comment"   'Fix x (#1)\n\n# Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>'
exit "$fail"
