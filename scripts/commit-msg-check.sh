#!/usr/bin/env bash
# Validate a commit message file (or, with --range A..B, every commit message in a range).
#   - first line: Conventional Commits, at most 72 characters
#   - no AI attribution or mention of an AI assistant as author
#
# Usage: scripts/commit-msg-check.sh <message-file>
#        scripts/commit-msg-check.sh --range <rev-range>
set -euo pipefail

types='feat|fix|docs|test|ci|chore|refactor|perf|build|style|revert'
header_re="^(${types})(\([a-z0-9._/-]+\))?!?: [^ ].*$"
# `.claude-plugin` is a required directory name, so it is allowed in messages.
forbidden_re='co-authored-by|generated with|claude|anthropic|🤖'

check_message() { # $1 = label, stdin = message
  local label="$1" msg header
  # Drop comment lines (git commit template) before checking.
  msg="$(grep -v '^#' || true)"
  header="$(printf '%s\n' "$msg" | head -n1)"

  if ! [[ "$header" =~ $header_re ]]; then
    echo "commit-msg: $label: header must follow Conventional Commits, e.g." >&2
    echo "  feat(openmp): add false-sharing reference" >&2
    echo "  allowed types: ${types//|/, }" >&2
    return 1
  fi
  if ((${#header} > 72)); then
    echo "commit-msg: $label: header is ${#header} characters (max 72)" >&2
    return 1
  fi
  if printf '%s\n' "$msg" | sed -E 's/\.claude-plugin//g' | grep -qiE "$forbidden_re"; then
    echo "commit-msg: $label: AI attribution or assistant mention is not allowed" >&2
    return 1
  fi
}

if [[ "${1:-}" == "--range" ]]; then
  range="${2:?usage: $0 --range <rev-range>}"
  status=0
  while read -r sha; do
    git log -1 --format=%B "$sha" | check_message "${sha:0:12}" || status=1
  done < <(git rev-list --no-merges "$range")
  exit "$status"
fi

check_message "message" < "${1:?usage: $0 <message-file>}"
