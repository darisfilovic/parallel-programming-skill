#!/usr/bin/env bash
# Fail if private or ignored files are committed or staged, even when force-added.
#
# Usage: scripts/forbidden-files-check.sh [--staged | --head]
#   --staged  check the paths in the index (pre-commit hook)
#   --head    check the paths committed at HEAD (default)
#
# Two layers:
#   1. any path that .gitignore marks as ignored (git check-ignore --no-index), so
#      .gitignore is the single source of truth for "never commit";
#   2. a built-in list of secret and private file names, which still applies if someone
#      weakens .gitignore.
#
# Exit status: 0 clean, 1 forbidden files found, 2 the check itself failed (fail closed).
set -euo pipefail

mode="${1:---head}"
root="$(git rev-parse --show-toplevel)"
cd "$root"

fail() { echo "forbidden-files-check: $*; refusing to pass" >&2; exit 2; }

case "$mode" in
  --staged) paths="$(git ls-files --cached)" || fail "cannot list staged paths" ;;
  --head)
    if ! git rev-parse --verify --quiet HEAD >/dev/null; then
      echo "forbidden-files-check: OK (no commits yet)"
      exit 0
    fi
    paths="$(git ls-tree -r --name-only HEAD)" || fail "cannot list HEAD paths"
    ;;
  *) echo "usage: $0 [--staged | --head]" >&2; exit 2 ;;
esac
[[ -n "$paths" ]] || { echo "forbidden-files-check: OK (no files)"; exit 0; }

# Layer 1: check-ignore exits 0 if some path is ignored, 1 if none, 128 on error.
status=0
ignored="$(printf '%s\n' "$paths" | git check-ignore --no-index --stdin)" || status=$?
((status <= 1)) || fail "git check-ignore failed (exit $status)"

# Layer 2: secret and private names, matched against the file name or the full path.
secret_re='(^|/)(CLAUDE(\.local)?\.md|WORKLOG\.md|\.privacy-patterns|\.env(\..*)?|\.netrc|credentials[^/]*\.json|[^/]*\.(pem|key|p12|pfx|jks|keystore|kdbx)|id_(rsa|dsa|ecdsa|ed25519)[^/]*)$|^(\.claude|materials)/'
status=0
named="$(printf '%s\n' "$paths" | grep -E "$secret_re")" || status=$?
((status <= 1)) || fail "grep failed (exit $status)"

bad="$(printf '%s\n%s\n' "$ignored" "$named" | sed '/^$/d' | sort -u)"
if [[ -n "$bad" ]]; then
  echo "forbidden-files-check: these files must never be committed ($mode):" >&2
  printf '%s\n' "$bad" | sed 's/^/  /' >&2
  exit 1
fi
echo "forbidden-files-check: OK ($mode)"
