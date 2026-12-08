#!/usr/bin/env bash
# Validate a commit message file (or, with --range A..B, every commit message in a range).
#   - header: Conventional Commits, at most 72 characters (merge commits are exempt)
#   - no AI attribution or mention of an AI assistant as author
#   - no invisible, bidi or control characters (they could hide an attribution line)
#
# Usage: scripts/commit-msg-check.sh <message-file>
#        scripts/commit-msg-check.sh --range <rev-range>
#
# Exit status: 0 valid, 1 invalid message, 2 the check itself failed (fail closed).
set -euo pipefail
# PCRE needs a UTF-8 locale for code points above 0xFF (HIDDEN_CHARS_PCRE).
export LC_ALL=C.UTF-8

root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
# shellcheck source=scripts/lib.sh
source "$root/scripts/lib.sh"

types='feat|fix|docs|test|ci|chore|refactor|perf|build|style|revert'
header_re="^(${types})(\([a-z0-9._/-]+\))?!?: [^ ].*$"
# The directory names `.claude-plugin` (required by plugins) and `.claude` (Claude Code's
# project directory, named in check and review notes) are allowed in messages: lowercase, with a
# leading dot, and not followed by more of a word. Any other spelling is still rejected.
forbidden_re='co-authored-by|generated with|claude|anthropic|🤖'
allowed_dir_re='\.claude(-plugin)?([^[:alnum:]_-]|$)'

fail() { echo "commit-msg: $*; refusing to pass" >&2; exit 2; }

# grep with an explicit status: 0 match, 1 no match, anything else is an error. Input comes
# from a here-string, never a pipe, so an early exit cannot turn into SIGPIPE (141).
matches() { # $1 = grep flags, $2 = pattern, $3 = text
  local status=0
  grep -q "$1" -e "$2" <<< "$3" || status=$?
  case "$status" in
    0) return 0 ;;
    1) return 1 ;;
    *) fail "grep failed (exit $status)" ;;
  esac
}

check_message() { # $1 = label, $2 = hook | range | merge, $3 = message
  local label="$1" mode="$2" msg="$3" header cc scissors guard
  if [[ "$mode" == hook ]]; then
    cc="$(git config --get core.commentChar || true)"
    [[ -n "$cc" && "$cc" != auto ]] || cc='#'
    # `git commit -v` appends the diff below a scissors line followed by git's own notice.
    # Cut only that exact two-line block, so a hand-typed scissors line in a -m message
    # cannot hide text from the scan.
    scissors="$cc ------------------------ >8 ------------------------"
    guard="$cc Do not modify or remove the line above."
    msg="$(awk -v s="$scissors" -v g="$guard" '
      cut { next }
      prev_is_scissors && $0 == g { cut = 1; next }
      prev_is_scissors { print held }
      $0 == s { prev_is_scissors = 1; held = $0; next }
      { prev_is_scissors = 0; print }
      END { if (prev_is_scissors && !cut) print held }' <<< "$msg")" ||
      fail "cannot parse the message"
    # The header is the first non-empty line that is not a comment.
    header="$(awk -v c="$cc" 'index($0, c) != 1 && NF { print; found = 1 } found { exit }' \
      <<< "$msg")" || fail "cannot parse the message"
  else
    # A committed message is final: nothing in it is a comment.
    header="${msg%%$'\n'*}"
  fi

  if [[ "$mode" != merge ]]; then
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
  fi
  # GitHub writes "@" + U+200B (zero-width space) in Dependabot and merge messages so that a
  # package name like @playwright/test does not mention a user. In committed messages
  # (--range) only that exact pair is allowed; any other hidden character, or a second one
  # after it, still fails. Messages typed locally (the hook) get no exception.
  local zwsp=$'\xe2\x80\x8b' hidden_scan="$msg"
  [[ "$mode" == hook ]] || hidden_scan="${msg//@${zwsp}/@}"
  if matches -P "$HIDDEN_CHARS_PCRE" "$hidden_scan"; then
    echo "commit-msg: $label: invisible, bidi or control characters are not allowed" >&2
    return 1
  fi
  # Every line is scanned, comments included: with --cleanup=verbatim a comment line stays
  # in the committed message.
  local scanned
  scanned="$(sed -E "s/${allowed_dir_re}/\\2/g" <<< "$msg")" || fail "cannot scan the message"
  if matches -iE "$forbidden_re" "$scanned"; then
    echo "commit-msg: $label: AI attribution or assistant mention is not allowed" >&2
    return 1
  fi
}

usage() { echo "usage: $0 <message-file> | --range <rev-range>" >&2; exit 2; }
(($# >= 1)) || usage

if [[ "$1" == "--range" ]]; then
  (($# == 2)) || usage
  range="$2"
  # List first, so an invalid range fails closed instead of checking nothing. Merge
  # commits are included: their messages are scanned for attribution too.
  shas="$(git rev-list "$range")" || fail "cannot list commits in range '$range'"
  status=0
  while read -r sha; do
    [[ -n "$sha" ]] || continue
    body="$(git log -1 --format=%B "$sha")" || fail "cannot read commit $sha"
    parents="$(git rev-list --parents -n 1 "$sha")" || fail "cannot read parents of $sha"
    mode=range
    [[ "$parents" == *" "*" "* ]] && mode=merge
    check_message "${sha:0:12}" "$mode" "$body" || status=1
  done <<< "$shas"
  exit "$status"
fi

(($# == 1)) || usage
file="$1"
msg="$(cat -- "$file")" || fail "cannot read $file"
check_message "message" hook "$msg"
