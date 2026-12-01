#!/usr/bin/env bash
# Privacy check: fail if committed or staged content contains personal data.
#
# Usage: scripts/privacy-check.sh [--staged | --head | --history]
#   --staged   scan the staged (index) contents (pre-commit hook)
#   --head     scan the committed tree at HEAD, i.e. what will be pushed (default)
#   --history  scan every commit reachable from any ref (run before publishing)
#
# Two pattern sets:
#   personal  exact names, hosts, hardware, from the gitignored file .privacy-patterns
#             (one extended regex per line). It never leaves the machine and is never
#             subject to the allowlist.
#   generic   home-directory paths and email addresses, built in. Documented
#             placeholders on the allowlist are accepted.
# Output names locations only (file:line); matched values are never printed.
#
# Exit status: 0 clean, 1 personal data found, 2 the scan itself failed (fail closed).
set -euo pipefail

mode="${1:---head}"
root="$(git rev-parse --show-toplevel)"
cd "$root"

fail() { echo "privacy-check: $*; refusing to pass" >&2; exit 2; }

case "$mode" in
  --staged) targets=(--cached) ;;
  --head)
    if ! git rev-parse --verify --quiet HEAD >/dev/null; then
      echo "privacy-check: OK (no commits yet)"
      exit 0
    fi
    targets=(HEAD)
    ;;
  --history)
    revs="$(git rev-list --all)" || fail "cannot list commits"
    [[ -n "$revs" ]] || { echo "privacy-check: OK (no commits yet)"; exit 0; }
    mapfile -t targets <<< "$revs"
    ;;
  *) echo "usage: $0 [--staged | --head | --history]" >&2; exit 2 ;;
esac
# Location fields: file:line for the index, rev:file:line for a tree.
nfields=3
[[ "$mode" == "--staged" ]] && nfields=2

tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmpdir"' EXIT

cat > "$tmpdir/generic" <<'EOF'
/home/[a-z_][a-z0-9_-]*/
/Users/[A-Za-z][A-Za-z0-9._-]*/
[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}
EOF
allow='noreply@github\.com|users\.noreply\.github\.com|@example\.(com|org)|/home/user/|/Users/user/|git@github\.com'

search() { # $1 = pattern file; prints matching lines; exit 2 if git grep fails
  local out status=0
  out="$(git grep -I -i -n -E -f "$1" "${targets[@]}" -- .)" || status=$?
  case "$status" in
    0) printf '%s\n' "$out" ;;
    1) ;;
    *) fail "scan failed (git grep exit $status)" ;;
  esac
}

hits=""
if [[ -f .privacy-patterns ]]; then
  # grep exits 1 when every line is a comment; anything above 1 is a read error.
  status=0
  grep -vE '^[[:space:]]*(#|$)' .privacy-patterns > "$tmpdir/personal" || status=$?
  ((status <= 1)) || fail "cannot read .privacy-patterns"
  if [[ -s "$tmpdir/personal" ]]; then
    out="$(search "$tmpdir/personal")" || exit 2
    hits+="$(printf '%s\n' "$out" | cut -d: -f1-"$nfields")"$'\n'
  fi
fi
out="$(search "$tmpdir/generic")" || exit 2
hits+="$(printf '%s\n' "$out" | grep -viE "$allow" | cut -d: -f1-"$nfields" || true)"

hits="$(printf '%s\n' "$hits" | sed '/^$/d' | sort -u)"
if [[ -n "$hits" ]]; then
  echo "privacy-check: personal data found ($mode). Locations:" >&2
  printf '%s\n' "$hits" | sed 's/^/  /' >&2
  exit 1
fi
echo "privacy-check: OK ($mode)"
