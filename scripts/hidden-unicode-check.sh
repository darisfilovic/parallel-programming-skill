#!/usr/bin/env bash
# Fail if text content contains invisible or bidirectional Unicode characters or ASCII
# control characters (other than tab, LF, CR). Such characters can hide instructions from
# human reviewers (prompt injection, "trojan source").
#
# Usage: scripts/hidden-unicode-check.sh [--staged | --head]
#   --staged  scan the staged (index) contents, i.e. exactly what will be committed
#   --head    scan the committed tree at HEAD, i.e. what will be pushed (default)
#
# Exit status: 0 clean, 1 characters found, 2 the scan itself failed (fail closed).
set -euo pipefail
# PCRE only accepts \x{...} code points above 0xFF in a UTF-8 locale.
export LC_ALL=C.UTF-8

mode="${1:---head}"
root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
cd "$root"
# shellcheck source=scripts/lib.sh
source "$root/scripts/lib.sh"

fail() { echo "hidden-unicode-check: $*; refusing to pass" >&2; exit 2; }

case "$mode" in
  --staged) target=(--cached) ;;
  --head)
    head="$(head_commit_or_unborn)" || fail "cannot resolve HEAD"
    if [[ -z "$head" ]]; then
      echo "hidden-unicode-check: OK (no commits yet)"
      exit 0
    fi
    target=(HEAD)
    ;;
  *) echo "usage: $0 [--staged | --head]" >&2; exit 2 ;;
esac

# The character classes are documented in scripts/lib.sh (HIDDEN_CHARS_PCRE).
pattern="$HIDDEN_CHARS_PCRE"

status=0
hits="$(git grep -a -n -P -e "$pattern" "${target[@]}" -- . "${BINARY_PATHSPECS[@]}")" || status=$?

case "$status" in
  0)
    echo "hidden-unicode-check: invisible or control characters found ($mode):" >&2
    # Print file:line only; a HEAD: prefix is dropped for readability.
    printf '%s\n' "$hits" | sed 's/^HEAD://' | cut -d: -f1-2 | sed 's/^/  /' >&2
    exit 1
    ;;
  1)
    echo "hidden-unicode-check: OK ($mode)"
    ;;
  *)
    echo "hidden-unicode-check: scan failed (git grep exit $status); refusing to pass" >&2
    exit 2
    ;;
esac
