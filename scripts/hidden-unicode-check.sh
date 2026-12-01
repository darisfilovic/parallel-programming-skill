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
root="$(git rev-parse --show-toplevel)"
cd "$root"
# shellcheck source=scripts/lib.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

case "$mode" in
  --staged) target=(--cached) ;;
  --head)
    if ! git rev-parse --verify --quiet HEAD >/dev/null; then
      echo "hidden-unicode-check: OK (no commits yet)"
      exit 0
    fi
    target=(HEAD)
    ;;
  *) echo "usage: $0 [--staged | --head]" >&2; exit 2 ;;
esac

# U+00AD soft hyphen, U+180E, U+200B-U+200F zero-width/marks, U+202A-U+202E bidi embeddings,
# U+2060-U+2064 invisible operators, U+2066-U+2069 bidi isolates, U+FEFF BOM/ZWNBSP,
# plus C0 controls except \t \n \r, and DEL.
pattern='[\x{00AD}\x{180E}\x{200B}-\x{200F}\x{202A}-\x{202E}\x{2060}-\x{2064}\x{2066}-\x{2069}\x{FEFF}]|[\x00-\x08\x0B\x0C\x0E-\x1F\x7F]'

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
