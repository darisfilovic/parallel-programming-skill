#!/usr/bin/env bash
# Shared definitions for the repository scripts. Source it; do not execute it.

# Tools that scripts/check.sh needs. scripts/ci-install-tools.sh installs the pinned CI
# versions; locally they come from the OS package manager or the tools/ lockfile.
# shellcheck disable=SC2034 # used by the scripts that source this file
REQUIRED_TOOLS=(git gitleaks shellcheck actionlint zizmor markdownlint-cli2 typos lychee jq node claude
  make gcc mpicc mpiexec valgrind cmake ctest)

# Content scans read every tracked file as text (git grep -a), so neither .gitattributes
# nor a NUL byte can hide a file from them. Only these binary formats are excluded.
# shellcheck disable=SC2034 # used by the scripts that source this file
BINARY_PATHSPECS=(
  ':(exclude,icase)*.png' ':(exclude,icase)*.jpg' ':(exclude,icase)*.jpeg'
  ':(exclude,icase)*.gif' ':(exclude,icase)*.webp' ':(exclude,icase)*.ico'
  ':(exclude,icase)*.pdf'
)

# Invisible, format, bidi and control characters that can hide text from human reviewers
# (Trojan Source, ASCII smuggling with Unicode tag characters). PCRE syntax; needs a UTF-8
# locale. Covers:
#   \p{Cf}  format characters: soft hyphen, zero-width chars, bidi embeddings, overrides
#           and isolates, U+061C, BOM, U+FFF9-FFFB, tag characters U+E0000-E007F
#   \p{Co}  private use       \p{Cn}  unassigned code points
#   \p{Zl} \p{Zp}  U+2028 line and U+2029 paragraph separators
#   U+0080-009F  C1 controls (U+009B is a terminal escape)
#   U+034F, U+115F, U+1160, U+3164, U+FFA0  invisible fillers
#   U+FE00-FE0F, U+E0100-E01EF  variation selectors
#   C0 controls except tab, LF, CR; and DEL
# shellcheck disable=SC2034 # used by the scripts that source this file
HIDDEN_CHARS_PCRE='[\p{Cf}\p{Co}\p{Cn}\p{Zl}\p{Zp}\x{0080}-\x{009F}\x{034F}\x{115F}\x{1160}\x{3164}\x{FFA0}\x{FE00}-\x{FE0F}\x{E0100}-\x{E01EF}]|[\x00-\x08\x0B\x0C\x0E-\x1F\x7F]'

# Prints the HEAD commit, or nothing in a repository that has no commits yet.
# Returns 2 when HEAD cannot be resolved although commits exist (a corrupt or dangling
# ref), so a broken repository is never mistaken for an empty one.
head_commit_or_unborn() {
  local any
  if git rev-parse --verify --quiet HEAD; then
    return 0
  fi
  any="$(git rev-list -n 1 --all)" || {
    echo "cannot list commits" >&2
    return 2
  }
  if [[ -n "$any" ]]; then
    echo "HEAD cannot be resolved although the repository has commits" >&2
    return 2
  fi
}

missing_tools() { # prints the required tools that are not on PATH
  local tool
  for tool in "${REQUIRED_TOOLS[@]}"; do
    command -v "$tool" >/dev/null 2>&1 || printf '%s\n' "$tool"
  done
}
