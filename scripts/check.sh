#!/usr/bin/env bash
# Local CI: the same checks the GitHub workflow runs. Run before every push
# (the pre-push hook does this automatically).
#
# Usage: scripts/check.sh
# Every check must pass; a missing tool is a failure, not a skip.
set -euo pipefail

root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
cd "$root"

failures=()
run() { # $1 = name, rest = command
  local name="$1"; shift
  printf '\n==> %s\n' "$name"
  if "$@"; then
    printf '    ok: %s\n' "$name"
  else
    printf '    FAILED: %s\n' "$name" >&2
    failures+=("$name")
  fi
}

# shellcheck source=scripts/lib.sh
source scripts/lib.sh
missing="$(missing_tools)"
if [[ -n "$missing" ]]; then
  echo "check.sh: missing required tools:" >&2
  printf '%s\n' "$missing" | sed 's/^/  /' >&2
  exit 1
fi

# The hooks are the first line of defense; warn loudly if they are not enabled.
if [[ -z "${CI:-}" && "$(git config --get core.hooksPath || true)" != ".githooks" ]]; then
  echo "check.sh: git hooks are not enabled; run scripts/setup-dev.sh" >&2
  exit 1
fi

files_of() { # $1 = name of the array to fill, rest = pathspecs; exits 2 if listing fails
  # NUL-separated, so names with spaces or non-ASCII characters are passed as they are,
  # not in git's C-quoted form (which linters would treat as a glob matching nothing).
  local -n _files="$1"
  local list
  shift
  list="$(mktemp)"
  if ! git ls-files -z -- "$@" > "$list"; then
    rm -f "$list"
    echo "check.sh: cannot list tracked files; refusing to pass" >&2
    exit 2
  fi
  _files=()
  mapfile -d '' -t _files < "$list"
  rm -f "$list"
}
md_files=() json_files=() workflow_files=() shell_files=()
files_of md_files '*.md'
files_of json_files '*.json'
files_of workflow_files '.github/workflows/*.yml' '.github/workflows/*.yaml'
files_of shell_files '*.sh' '.githooks/*'

run "check scripts regression tests" scripts/test-checks.sh
run "forbidden files" scripts/forbidden-files-check.sh --head
run "privacy" scripts/privacy-check.sh --head
run "hidden unicode" scripts/hidden-unicode-check.sh --head
run "secrets (gitleaks, full history)" \
  gitleaks git --no-banner --redact --log-level warn .
check_commit_messages() {
  local base
  base="$(git merge-base HEAD origin/main 2>/dev/null || git merge-base HEAD main 2>/dev/null || true)"
  if [[ -z "$base" ]]; then
    echo "no main branch to compare against"
    return 1
  fi
  if [[ "$base" == "$(git rev-parse HEAD)" ]]; then
    # On main itself: check every commit message in the history.
    scripts/commit-msg-check.sh --range HEAD
  else
    scripts/commit-msg-check.sh --range "$base..HEAD"
  fi
}

check_exec_bits() {
  local status=0 f
  for f in "$@"; do
    [[ -x "$f" ]] || { echo "not executable: $f"; status=1; }
  done
  return "$status"
}

check_json() {
  local f
  for f in "$@"; do
    jq empty "$f" || return 1
  done
}

run "commit messages" check_commit_messages

if ((${#shell_files[@]})); then
  run "shellcheck" shellcheck --severity=style --external-sources -- "${shell_files[@]}"
  # scripts/lib.sh is sourced, never executed, so it must not need an executable bit.
  executables=()
  for f in "${shell_files[@]}"; do
    [[ "$f" == scripts/lib.sh ]] || executables+=("$f")
  done
  run "executable bits on scripts and hooks" check_exec_bits "${executables[@]}"
fi

if ((${#json_files[@]})); then
  run "json syntax" check_json "${json_files[@]}"
fi
if ((${#workflow_files[@]})); then
  run "actionlint" actionlint -- "${workflow_files[@]}"
  run "zizmor" zizmor --offline --persona=regular -- "${workflow_files[@]}"
fi
if ((${#md_files[@]})); then
  run "markdownlint" markdownlint-cli2 -- "${md_files[@]}"
  run "links (offline)" lychee --offline --no-progress --include-fragments -- "${md_files[@]}"
fi
run "typos" typos

# The eval runner reads the suite from the manifest's experimental.evals (default: evals).
# No existence guard: a missing or moved suite must fail here, not skip the check.
eval_regex_check() {
  local manifest=plugins/parallel/.claude-plugin/plugin.json evals
  evals="$(jq -er '.experimental.evals // "evals"' "$manifest")" || {
    echo "cannot read experimental.evals from $manifest"
    return 2
  }
  node scripts/eval-regex-check.mjs --tracked "plugins/parallel/$evals" \
    tests/eval-regex-samples.json
}
run "eval regex graders" eval_regex_check

run "plugin validate" claude plugin validate --strict plugins/parallel
# validate does not check the 1024-character limit of skill descriptions.
run "skill descriptions" scripts/skill-description-check.sh
run "marketplace validate" claude plugin validate --strict .

# No existence test: if the directory moves, this step must fail, not silently vanish.
examples_dir=plugins/parallel/skills/parallel-programming/examples
# A fresh build directory, so stale binaries built with older flags cannot pass.
if ! examples_build="$(mktemp -d)"; then
  echo "check.sh: cannot create a build directory for the examples; refusing to pass" >&2
  exit 2
fi
trap 'rm -rf -- "${examples_build:?}"' EXIT
run "examples: build and test" make -C "$examples_dir" test BUILD_ROOT="$examples_build"

printf '\n'
if ((${#failures[@]})); then
  echo "check.sh: ${#failures[@]} check(s) failed: ${failures[*]}" >&2
  exit 1
fi
if [[ -s "$examples_build/skipped.txt" ]]; then
  echo "check.sh: all checks passed, but these did not run here (CI runs them):"
  cat "$examples_build/skipped.txt"
else
  echo "check.sh: all checks passed"
fi
