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

check_message() { # $1 = label, $2 = hook | range, stdin = message
  local label="$1" mode="$2" msg header cc scissors
  msg="$(cat)"
  if [[ "$mode" == hook ]]; then
    # The hook sees the raw message file. Everything below git's scissors line is the
    # `git commit -v` diff, not the message.
    cc="$(git config --get core.commentChar || true)"
    [[ -n "$cc" && "$cc" != auto ]] || cc='#'
    scissors="$cc ------------------------ >8 ------------------------"
    msg="$(printf '%s\n' "$msg" | awk -v s="$scissors" '$0 == s { exit } { print }')"
    # The header is the first non-empty line that is not a comment.
    header="$(printf '%s\n' "$msg" | awk -v c="$cc" 'index($0, c) != 1 && NF { print; exit }')"
  else
    # A committed message is final: nothing in it is a comment.
    header="$(printf '%s\n' "$msg" | head -n1)"
  fi
  # The attribution scan covers every line, comments included: with --cleanup=verbatim a
  # comment line stays in the committed message.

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
  # List first, so an invalid range fails closed (exit 2) instead of checking nothing.
  if ! shas="$(git rev-list --no-merges "$range")"; then
    echo "commit-msg: cannot list commits in range '$range'; refusing to pass" >&2
    exit 2
  fi
  status=0
  while read -r sha; do
    [[ -n "$sha" ]] || continue
    if ! body="$(git log -1 --format=%B "$sha")"; then
      echo "commit-msg: cannot read commit $sha; refusing to pass" >&2
      exit 2
    fi
    printf '%s\n' "$body" | check_message "${sha:0:12}" range || status=1
  done <<< "$shas"
  exit "$status"
fi

check_message "message" hook < "${1:?usage: $0 <message-file>}"
