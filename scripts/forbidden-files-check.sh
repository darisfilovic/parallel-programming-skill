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
# Paths are handled NUL-separated so that names with spaces, quotes or non-ASCII
# characters are matched as they are, not in git's C-quoted form.
#
# Exit status: 0 clean, 1 forbidden files found, 2 the check itself failed (fail closed).
set -euo pipefail

mode="${1:---head}"
root="$(git rev-parse --show-toplevel)"
cd "$root"

fail() { echo "forbidden-files-check: $*; refusing to pass" >&2; exit 2; }

tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmpdir"' EXIT
paths="$tmpdir/paths"

case "$mode" in
  --staged) git ls-files -z --cached > "$paths" || fail "cannot list staged paths" ;;
  --head)
    if ! git rev-parse --verify --quiet HEAD >/dev/null; then
      echo "forbidden-files-check: OK (no commits yet)"
      exit 0
    fi
    git ls-tree -r -z --name-only HEAD > "$paths" || fail "cannot list HEAD paths"
    ;;
  *) echo "usage: $0 [--staged | --head]" >&2; exit 2 ;;
esac
[[ -s "$paths" ]] || { echo "forbidden-files-check: OK (no files)"; exit 0; }

# Layer 1: check-ignore exits 0 if some path is ignored, 1 if none, 128 on error.
status=0
git check-ignore --no-index --stdin -z < "$paths" > "$tmpdir/ignored" || status=$?
((status <= 1)) || fail "git check-ignore failed (exit $status)"

# Layer 2: secret and private names, matched on the file name or the full path. Names may
# carry any prefix (prod.env, deploy_id_ed25519) because .gitignore may not list them.
secret_re='(^|/)(CLAUDE(\.local)?\.md|WORKLOG\.md|\.privacy-patterns|[^/]*\.env(\.[^/]*)?|\.netrc|[^/]*credentials[^/]*\.json|[^/]*\.(pem|key|p12|pfx|jks|keystore|kdbx)|[^/]*id_(rsa|dsa|ecdsa|ed25519)[^/]*)$|^(\.claude|materials)/'
status=0
grep -zE "$secret_re" < "$paths" > "$tmpdir/named" || status=$?
((status <= 1)) || fail "grep failed (exit $status)"

bad="$(cat "$tmpdir/ignored" "$tmpdir/named" | tr '\0' '\n' | sed '/^$/d' | sort -u)"
if [[ -n "$bad" ]]; then
  echo "forbidden-files-check: these files must never be committed ($mode):" >&2
  printf '%s\n' "$bad" | sed 's/^/  /' >&2
  exit 1
fi
echo "forbidden-files-check: OK ($mode)"
