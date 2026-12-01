#!/usr/bin/env bash
# Shared definitions for the repository scripts. Source it; do not execute it.

# Tools that scripts/check.sh needs. scripts/ci-install-tools.sh installs the pinned CI
# versions; locally they come from the OS package manager or the tools/ lockfile.
# shellcheck disable=SC2034 # used by the scripts that source this file
REQUIRED_TOOLS=(git gitleaks shellcheck actionlint zizmor markdownlint-cli2 typos lychee jq claude)

missing_tools() { # prints the required tools that are not on PATH
  local tool
  for tool in "${REQUIRED_TOOLS[@]}"; do
    command -v "$tool" >/dev/null 2>&1 || printf '%s\n' "$tool"
  done
}
