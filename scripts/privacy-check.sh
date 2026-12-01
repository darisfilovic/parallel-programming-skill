#!/usr/bin/env bash
# Privacy check: fail if tracked or staged content contains personal data.
#
# Usage: scripts/privacy-check.sh [--staged | --all | --history]
#   --staged   check staged file contents (pre-commit hook)
#   --all      check all tracked files in the working tree (default; check.sh and CI)
#   --history  check every commit reachable from any ref (run before publishing)
#
# Two pattern sets:
#   personal  exact names, hosts, hardware, from the gitignored file .privacy-patterns
#             (one extended regex per line). It never leaves the machine and is never
#             subject to the allowlist.
#   generic   home-directory paths and email addresses, built in. Documented
#             placeholders on the allowlist are accepted.
# Output names locations only (file:line); matched values are never printed.
set -euo pipefail

mode="${1:---all}"
root="$(git rev-parse --show-toplevel)"
cd "$root"

case "$mode" in
  --staged)  targets=(--cached) ;;
  --all)     targets=() ;;
  --history) mapfile -t targets < <(git rev-list --all) ;;
  *) echo "usage: $0 [--staged | --all | --history]" >&2; exit 2 ;;
esac
# Fields that identify a location: file:line, or rev:file:line in history mode.
nfields=2
[[ "$mode" == "--history" ]] && nfields=3

tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmpdir"' EXIT

cat > "$tmpdir/generic" <<'EOF'
/home/[a-z_][a-z0-9_-]*/
/Users/[A-Za-z][A-Za-z0-9._-]*/
[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}
EOF
allow='noreply@github\.com|users\.noreply\.github\.com|@example\.(com|org)|/home/user/|/Users/user/|git@github\.com'

search() { # $1 = pattern file; prints matching lines (location + text)
  git grep -I -i -n -E -f "$1" "${targets[@]}" -- . 2>/dev/null || true
}

hits=""
if [[ -f .privacy-patterns ]]; then
  grep -vE '^[[:space:]]*(#|$)' .privacy-patterns > "$tmpdir/personal" || true
  if [[ -s "$tmpdir/personal" ]]; then
    hits+="$(search "$tmpdir/personal" | cut -d: -f1-"$nfields")"$'\n'
  fi
fi
hits+="$(search "$tmpdir/generic" | grep -viE "$allow" | cut -d: -f1-"$nfields" || true)"

hits="$(printf '%s\n' "$hits" | sed '/^$/d' | sort -u)"
if [[ -n "$hits" ]]; then
  echo "privacy-check: personal data found ($mode). Locations:" >&2
  printf '%s\n' "$hits" | sed 's/^/  /' >&2
  exit 1
fi
echo "privacy-check: OK ($mode)"
