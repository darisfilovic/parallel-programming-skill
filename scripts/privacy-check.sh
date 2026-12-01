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
root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
cd "$root"
# shellcheck source=scripts/lib.sh
source "$root/scripts/lib.sh"

fail() { echo "privacy-check: $*; refusing to pass" >&2; exit 2; }

case "$mode" in
  --staged) targets=(--cached) ;;
  --head)
    head="$(head_commit_or_unborn)" || fail "cannot resolve HEAD"
    if [[ -z "$head" ]]; then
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
/home/[A-Za-z_][A-Za-z0-9._-]*/
/Users/[A-Za-z][A-Za-z0-9._-]*/
[A-Za-z]:\\Users\\[^\\/]+\\
[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}
EOF
# Allowed values, compared against each whole match (lowercased), never against the whole
# line: a line with an allowed placeholder and a real path must still fail.
allow='^(noreply@github\.com|[^@]+@users\.noreply\.github\.com|[^@]+@example\.(com|org)|git@github\.com|/home/user/|/users/user/|[a-z]:\\users\\user\\)$'

search() { # $1 = pattern file, then extra git grep flags; exit 2 if git grep fails
  local file="$1" out status=0
  shift
  out="$(git grep -a -i -n -E "$@" -f "$file" "${targets[@]}" -- . "${BINARY_PATHSPECS[@]}")" || status=$?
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
# -o prints one line per match: <location>:<match>. The pattern is passed through ENVIRON
# because awk -v would turn "\." into "." (any character).
out="$(search "$tmpdir/generic" -o)" || exit 2
hits+="$(printf '%s\n' "$out" | ALLOW="$allow" awk -F: -v n="$nfields" '
  NF == 0 { next }
  {
    loc = $1
    for (i = 2; i <= n; i++) loc = loc ":" $i
    match_value = tolower(substr($0, length(loc) + 2))
    if (match_value !~ ENVIRON["ALLOW"]) print loc
  }')"

hits="$(printf '%s\n' "$hits" | sed '/^$/d' | sort -u)"
if [[ -n "$hits" ]]; then
  echo "privacy-check: personal data found ($mode). Locations:" >&2
  printf '%s\n' "$hits" | sed 's/^/  /' >&2
  exit 1
fi
echo "privacy-check: OK ($mode)"
