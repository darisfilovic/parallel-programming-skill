#!/usr/bin/env bash
# One-time setup for a fresh clone: enable the repository's git hooks and report any
# missing tools. Safe to run again.
#
# Usage: scripts/setup-dev.sh
set -euo pipefail

root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
cd "$root"
# shellcheck source=scripts/lib.sh
source scripts/lib.sh

# Git runs hooks from .git/hooks unless core.hooksPath points elsewhere.
git config --local core.hooksPath .githooks
if [[ "$(git config --local --get core.hooksPath)" != ".githooks" ]]; then
  echo "setup-dev: failed to set core.hooksPath" >&2
  exit 1
fi
echo "setup-dev: git hooks enabled (core.hooksPath=.githooks)"

missing="$(missing_tools)"
if [[ -n "$missing" ]]; then
  echo "setup-dev: missing tools needed by scripts/check.sh:" >&2
  printf '%s\n' "$missing" | sed 's/^/  /' >&2
  exit 1
fi
echo "setup-dev: all required tools found. Run scripts/check.sh to verify."
