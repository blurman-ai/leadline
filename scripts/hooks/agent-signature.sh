#!/usr/bin/env bash
# Agent signature check shared by commit-msg and pre-push (source this file, then call
# agent_signature_problem <message-file>; it prints the reason and returns 1 when the message
# is not acceptable).
#
# Every commit names who wrote it. An agent commit ends with
#
#   Co-Authored-By: <tool and model with version> <address>
#
# written by the agent itself: the model knows its own name, a clone-wide setting does not
# (several harnesses and models work in one clone). The address is the vendor's noreply where
# there is one, otherwise agent@localhost:
#
#   Claude …            <noreply@anthropic.com>
#   GPT … / Codex …     <noreply@openai.com>
#   Gemini … / Antigravity … <noreply@google.com>
#   DeepSeek …          <noreply@deepseek.com>
#   Qwen …              <qwen-coder@alibabacloud.com>
#   Cursor …            <cursoragent@cursor.com>
#   Devin …             <158243242+devin-ai-integration[bot]@users.noreply.github.com>
#   any other tool      <agent@localhost>        e.g. OpenCode SubQ Savant 1.4 <agent@localhost>
#
# GitHub shows a co-author only in the `Name <email>` form. The name must carry the model and
# its version (a digit): "Claude Code", "Devin" or "OpenCode" alone do not say which model wrote
# the change. A hand-made commit carries `Agent-Env: route=manual` instead
# (AGENT_MANUAL_COMMIT=1 git commit …; prepare-commit-msg writes it). Merges, git-written reverts
# and autosquash commits are exempt.

agent_signature_exempt() { # <message-file>
  local first
  first="$(sed -n 1p "$1")"
  case "$first" in
    Merge\ * | fixup!\ * | squash!\ * | amend!\ *) return 0 ;;
    "Revert \""*) grep -qE '^This reverts commit [0-9a-f]{7,}' "$1" && return 0 ;;
  esac
  return 1
}

# Vendor of a known address; empty for agent@localhost (any tool).
agent_signature_vendor_re() { # <address>
  case "$1" in
    noreply@anthropic.com) echo '^Claude ' ;;
    noreply@openai.com) echo '^(GPT|Codex|o[0-9])' ;;
    noreply@google.com) echo '^(Gemini|Antigravity)' ;;
    noreply@deepseek.com) echo '^DeepSeek ' ;;
    qwen-coder@alibabacloud.com) echo '^Qwen' ;;
    cursoragent@cursor.com) echo '^Cursor ' ;;
    158243242+devin-ai-integration\[bot\]@users.noreply.github.com) echo '^Devin ' ;;
    agent@localhost) echo '' ;;
    *) echo '!' ;;
  esac
}

agent_signature_problem() { # <message-file>
  local msg="$1" lines line name mail vre found=""
  agent_signature_exempt "$msg" && return 0
  # Comment lines are stripped by git; trailers are compared case-insensitively.
  if grep -v '^#' "$msg" | grep -qiE '^Agent-Env:.*route=manual'; then
    return 0
  fi
  lines="$(grep -v '^#' "$msg" | grep -iE '^Co-Authored-By:' || true)"
  if [ -z "$lines" ]; then
    echo "no Co-Authored-By line (and no Agent-Env: route=manual)"
    return 1
  fi
  while IFS= read -r line; do
    if ! printf '%s\n' "$line" | grep -qiE '^Co-Authored-By:[[:space:]]+[^<>]*[^<>[:space:]][[:space:]]+<[^<>[:space:]]+@[^<>[:space:]]+>[[:space:]]*$'; then
      echo "not 'Name <email>': $line"
      return 1
    fi
    name="$(printf '%s\n' "$line" | sed -E 's/^[^:]*:[[:space:]]+//; s/[[:space:]]*<[^>]*>[[:space:]]*$//')"
    mail="$(printf '%s\n' "$line" | sed -E 's/.*<([^>]*)>[[:space:]]*$/\1/')"
    if ! printf '%s' "$name" | grep -q '[0-9]'; then
      echo "no model version in the name '$name': write the model, e.g. 'Claude Opus 5.5', 'DeepSeek V4', 'OpenCode SubQ Savant 1.4'"
      return 1
    fi
    vre="$(agent_signature_vendor_re "$mail")"
    if [ "$vre" = "!" ]; then
      echo "unknown address <$mail>: use the vendor noreply address from scripts/hooks/agent-signature.sh, otherwise <agent@localhost>"
      return 1
    fi
    if [ -n "$vre" ] && ! printf '%s' "$name" | grep -qE "$vre"; then
      echo "name '$name' does not match the address <$mail>"
      return 1
    fi
    found=1
  done <<< "$lines"
  [ -n "$found" ] && return 0
  echo "no Co-Authored-By line"
  return 1
}
