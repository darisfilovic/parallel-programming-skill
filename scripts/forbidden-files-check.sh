#!/usr/bin/env bash
# Fail if private, local-only files are tracked or staged (even if force-added).
#
# Usage: scripts/forbidden-files-check.sh [--staged]
set -euo pipefail

root="$(git rev-parse --show-toplevel)"
cd "$root"

if [[ "${1:-}" == "--staged" ]]; then
  mapfile -t files < <(git diff --cached --name-only --diff-filter=ACMR)
else
  mapfile -t files < <(git ls-files)
fi

forbidden='^(CLAUDE\.md|CLAUDE\.local\.md|WORKLOG\.md|\.privacy-patterns|\.claude/.*|materials/.*|.*\.env(\..*)?|.*\.(pem|key|p12|pfx)|.*id_(rsa|ed25519|ecdsa)(\.pub)?)$'

bad="$(printf '%s\n' "${files[@]}" | grep -E "$forbidden" || true)"
if [[ -n "$bad" ]]; then
  echo "forbidden-files-check: these files must never be committed:" >&2
  printf '  %s\n' "$bad" >&2
  exit 1
fi
echo "forbidden-files-check: OK"
