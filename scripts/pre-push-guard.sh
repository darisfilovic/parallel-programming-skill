#!/usr/bin/env bash
# Guard for the pre-push hook. Reads git's pre-push input on stdin:
#   <local ref> <local sha> <remote ref> <remote sha>
# and refuses the push unless:
#   - no ref is pushed to main;
#   - every pushed commit is the checked-out HEAD (scripts/check.sh checks HEAD and the
#     working tree, so anything else would go out unchecked);
#   - the working tree matches HEAD: no uncommitted changes and no untracked files that
#     the linters would read.
# Deleting a remote branch (all-zero local sha) is allowed.
#
# Exit status: 0 allowed, 1 refused, 2 the guard itself failed (fail closed).
set -euo pipefail

root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
cd "$root"

refuse() { echo "pre-push: $*" >&2; exit 1; }
fail() { echo "pre-push: $*; refusing to push" >&2; exit 2; }

head="$(git rev-parse --verify HEAD)" || fail "cannot resolve HEAD"
zero_re='^0+$'

while read -r local_ref local_sha remote_ref _remote_sha; do
  [[ -n "${local_ref:-}" ]] || continue
  if [[ "$remote_ref" == "refs/heads/main" ]]; then
    refuse "pushing to main is not allowed. Open a pull request instead."
  fi
  [[ "$local_sha" =~ $zero_re ]] && continue # deleting a remote ref
  commit="$(git rev-parse --verify --quiet "${local_sha}^{commit}")" ||
    fail "cannot resolve pushed object $local_sha"
  if [[ "$commit" != "$head" ]]; then
    refuse "$local_ref is not the checked-out HEAD, so the checks would not cover it. Check it out and push from there."
  fi
done

if ! git diff --quiet HEAD --; then
  refuse "tracked files have uncommitted changes; commit or stash them first."
fi
untracked="$(git ls-files --others --exclude-standard)" || fail "cannot list untracked files"
if [[ -n "$untracked" ]]; then
  refuse "untracked files would be read by the checks but are not pushed; add or remove them first."
fi
