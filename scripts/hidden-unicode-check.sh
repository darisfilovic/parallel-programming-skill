#!/usr/bin/env bash
# Fail if tracked text files contain invisible or bidirectional Unicode characters or
# ASCII control characters (other than tab, LF, CR). Such characters can hide
# instructions from human reviewers (prompt injection, "trojan source").
#
# Usage: scripts/hidden-unicode-check.sh [--staged]
set -euo pipefail

root="$(git rev-parse --show-toplevel)"
cd "$root"

if [[ "${1:-}" == "--staged" ]]; then
  mapfile -t files < <(git diff --cached --name-only --diff-filter=ACMR)
else
  mapfile -t files < <(git ls-files)
fi
((${#files[@]})) || { echo "hidden-unicode-check: OK (no files)"; exit 0; }

# U+00AD soft hyphen, U+180E, U+200B-U+200F zero-width/marks, U+202A-U+202E bidi embeddings,
# U+2060-U+2064 invisible operators, U+2066-U+2069 bidi isolates, U+FEFF BOM/ZWNBSP,
# plus C0 controls except \t \n \r, and DEL.
pattern='[\x{00AD}\x{180E}\x{200B}-\x{200F}\x{202A}-\x{202E}\x{2060}-\x{2064}\x{2066}-\x{2069}\x{FEFF}]|[\x00-\x08\x0B\x0C\x0E-\x1F\x7F]'

if hits="$(grep -InP "$pattern" -- "${files[@]}" 2>/dev/null)"; then
  echo "hidden-unicode-check: invisible or control characters found:" >&2
  printf '%s\n' "$hits" | cut -d: -f1-2 >&2
  exit 1
fi
echo "hidden-unicode-check: OK"
