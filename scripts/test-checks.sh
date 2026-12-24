#!/usr/bin/env bash
# Regression tests for the check scripts and git hooks, including their failure modes.
#
# Each case states the exit status it expects:
#   0  clean input passes
#   1  a planted violation is caught
#   2  a broken scan (simulated git failure, bad input, corrupt repository) fails closed
# Cases that print results also assert that no personal value leaks into the output.
#
# Runs in throwaway repositories under a temp dir and never touches the real repository.
# Usage: scripts/test-checks.sh
set -euo pipefail

src="$(git rev-parse --show-toplevel)"
work="$(mktemp -d)"
trap 'chmod -R u+rwx "$work" 2>/dev/null; rm -rf "$work"' EXIT

# --- Throwaway repository, isolated from the user's git configuration -------------------
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
unset CI # check.sh behaves differently under CI; tests set it explicitly where needed
repo="$work/repo"
mkdir -p "$repo"
cp -R "$src/scripts" "$repo/scripts"
cp -R "$src/.githooks" "$repo/.githooks"
cp "$src/.gitignore" "$repo/.gitignore"
cd "$repo"
git init -q -b main
git config user.name "Test"
git config user.email "test@example.com"
git config commit.gpgsign false

# Fixture values are assembled at runtime, so this file itself passes the privacy check.
at='@'
personal='zzpersonal''zz'
real_path="/ho""me/alice/src"
dotted_path="/ho""me/alice.smith/src"
real_mac_path="/Us""ers/alice/Desktop"
win_path='C:''\Users\alice\Desktop'
win_placeholder='C:''\Users\user\Desktop'
real_email="bob${at}corp.io"
fake_noreply_email="a${at}usersxnoreplyxgithub.com"

printf '%s\n' '# test personal pattern' "$personal" > "$work/privacy-patterns"
cp "$work/privacy-patterns" .privacy-patterns # gitignored
git add .gitignore scripts .githooks
git commit -q -m "chore: init"

# A git wrapper that fails one chosen subcommand with git's own fatal status (128), so a
# script's explicit exit 2 is distinguishable from the wrapper's status passing through.
shim="$work/shim"
mkdir -p "$shim"
real_git="$(command -v git)"
cat > "$shim/git" <<EOF
#!/usr/bin/env bash
if [[ -n "\${FAIL_GIT_SUBCMD:-}" && "\${1:-}" == "\$FAIL_GIT_SUBCMD" ]]; then
  echo "shim: simulated failure of git \$1" >&2
  exit 128
fi
exec "$real_git" "\$@"
EOF
chmod +x "$shim/git"
broken_git() { # $1 = subcommand to fail, rest = command
  local sub="$1"
  shift
  env FAIL_GIT_SUBCMD="$sub" PATH="$shim:$PATH" "$@"
}

# --- Helpers ------------------------------------------------------------------------------
passed=0
failed=0
expect() { # $1 = expected exit status, $2 = description, rest = command
  local want="$1" desc="$2" got=0
  shift 2
  "$@" >"$work/out" 2>&1 || got=$?
  if [[ "$got" == "$want" ]]; then
    passed=$((passed + 1))
  else
    failed=$((failed + 1))
    echo "FAIL: $desc (want exit $want, got $got)"
    sed 's/^/      /' "$work/out"
  fi
}
refute_output() { # $1 = description, rest = strings that must not appear in the last output
  local desc="$1" s leaked=0
  shift
  for s in "$@"; do
    if grep -qF -- "$s" "$work/out"; then leaked=1; fi
  done
  if ((leaked)); then
    failed=$((failed + 1))
    echo "FAIL: $desc (a matched value appears in the output)"
  else
    passed=$((passed + 1))
  fi
}
assert_output() { # $1 = description, $2 = string that must appear in the last output
  if grep -qF -- "$2" "$work/out"; then
    passed=$((passed + 1))
  else
    failed=$((failed + 1))
    echo "FAIL: $1 (expected output: $2)"
  fi
}
reset_repo() { # back to a clean tree with the test pattern file in place
  git reset -q --hard
  git clean -q -f -d -x
  cp "$work/privacy-patterns" .privacy-patterns
}
stage() { # $1 = path, $2 = content (printf format)
  mkdir -p "$(dirname "$1")"
  # shellcheck disable=SC2059 # the content is a printf format on purpose (escapes)
  printf "$2" > "$1"
  git add -f -- "$1"
}
commit_file() { # $1 = path, $2 = content (printf format); commits it without hooks
  stage "$1" "$2"
  git commit -q -m "test: fixture"
}
msg() { # $1 = commit message; prints the path of a message file
  printf '%s\n' "$1" > "$work/msg"
  echo "$work/msg"
}
with_broken_head() { # runs a command while HEAD points at a corrupt ref
  local saved status=0
  saved="$(git rev-parse HEAD)"
  printf 'garbage\n' > .git/refs/heads/main
  "$@" || status=$?
  printf '%s\n' "$saved" > .git/refs/heads/main
  return "$status"
}
in_dir() { # $1 = directory, rest = command run there in a subshell
  local dir="$1"
  shift
  (cd "$dir" && "$@")
}
init_main="$(git rev-parse HEAD)"

# --- hidden-unicode-check -----------------------------------------------------------------
u=scripts/hidden-unicode-check.sh
reset_repo; stage a.md 'clean text, accents \xc3\xa9, em dash \xe2\x80\x94, emoji \xf0\x9f\x98\x80\n'
expect 0 "unicode: ordinary non-ASCII text passes" $u --staged
for case in 'zero-width space:\xe2\x80\x8b' 'bidi override U+202E:\xe2\x80\xae' \
            'bidi isolate U+2067:\xe2\x81\xa7' 'BOM U+FEFF:\xef\xbb\xbf' \
            'soft hyphen:\xc2\xad' 'tag character U+E0041:\xf3\xa0\x81\x81' \
            'arabic letter mark U+061C:\xd8\x9c' 'line separator U+2028:\xe2\x80\xa8' \
            'C1 control U+009B:\xc2\x9b' 'variation selector U+FE0F:\xef\xb8\x8f' \
            'hangul filler U+3164:\xe3\x85\xa4' 'escape character:\x1b[8m' 'bell:\x07'; do
  reset_repo; stage a.md "a${case#*:}b\n"
  expect 1 "unicode: ${case%%:*} is caught" $u --staged
done
reset_repo; stage a.md 'a\xe2\x80\x8bb\n'; printf 'ab\n' > a.md
expect 1 "unicode: hidden char in index, clean working tree" $u --staged
reset_repo; stage a.md 'clean\n'; printf 'a\xe2\x80\x8bb\n' > a.md
expect 0 "unicode: clean index, dirty working tree" $u --staged
reset_repo; commit_file a.md 'a\xe2\x80\x8bb\n'
expect 1 "unicode: hidden char committed at HEAD" $u --head
git reset -q --hard "$init_main"
reset_repo; stage .gitattributes '*.md binary\n'; stage a.md 'a\xe2\x80\x8bb\n'
expect 1 "unicode: .gitattributes binary does not hide a file" $u --staged
reset_repo; stage a.md '\x00\nx\xe2\x80\xaey\n'
expect 1 "unicode: a NUL byte does not hide a file" $u --staged
reset_repo; stage logo.png 'a\xe2\x80\x8bb\n'
expect 0 "unicode: listed binary formats are excluded" $u --staged
reset_repo
expect 0 "unicode: clean HEAD" $u --head
expect 2 "unicode: git grep failure fails closed" broken_git grep $u --staged
expect 2 "unicode: git grep failure fails closed (HEAD)" broken_git grep $u --head
expect 2 "unicode: corrupt HEAD fails closed" with_broken_head $u --head
expect 2 "unicode: unknown argument" $u --bogus

# --- privacy-check ------------------------------------------------------------------------
p=scripts/privacy-check.sh
reset_repo; stage a.txt 'nothing personal\n'
expect 0 "privacy: clean staged file" $p --staged
reset_repo; stage a.txt "built by $personal\n"
expect 1 "privacy: personal pattern" $p --staged
refute_output "privacy: personal value is not printed" "$personal"
for value in "$real_path" "$dotted_path" "$real_mac_path" "$real_email"; do
  reset_repo; stage a.txt "x $value y\n"
  expect 1 "privacy: $value is caught" $p --staged
  refute_output "privacy: $value is not printed" "alice" "corp.io"
done
reset_repo; printf 'x %s y\n' "$win_path" > a.txt; git add a.txt
expect 1 "privacy: Windows home path is caught" $p --staged
refute_output "privacy: Windows path is not printed" "alice"
reset_repo; printf 'see %s, /home/user/x, /Users/user/y, a@example.com, noreply@github.com\n' \
  "$win_placeholder" > a.txt; git add a.txt
expect 0 "privacy: allowlisted placeholders only" $p --staged
reset_repo; stage a.txt "clone git${at}github.com:x/y.git into $real_path\n"
expect 1 "privacy: allowlisted value does not hide a real path on the same line" $p --staged
reset_repo; stage a.txt "mail noreply${at}github.com and $real_email\n"
expect 1 "privacy: allowlisted email does not hide a real email on the same line" $p --staged
reset_repo; stage a.txt "$fake_noreply_email\n"
expect 1 "privacy: allowlist dots are literal" $p --staged
reset_repo; stage a.txt "$personal git${at}github.com\n"
expect 1 "privacy: personal patterns ignore the allowlist" $p --staged
reset_repo; stage a.txt 'clean\n'; printf '%s\n' "$personal" > a.txt
expect 0 "privacy: --staged reads the index, not the working tree" $p --staged
reset_repo; stage .gitattributes '*.txt binary\n'; stage a.txt "$personal\n"
expect 1 "privacy: .gitattributes binary does not hide a file" $p --staged
reset_repo; stage a.txt "\x00\n$real_path\n"
expect 1 "privacy: a NUL byte does not hide a file" $p --staged
# --head is the mode check.sh and CI use.
reset_repo; commit_file a.txt "contact $real_email\n"
expect 1 "privacy: --head catches committed data" $p --head
refute_output "privacy: --head does not print the value" "corp.io"
git reset -q --hard "$init_main"
reset_repo; commit_file a.txt 'see /home/user/x and a@example.com\n'
expect 0 "privacy: --head accepts allowlisted placeholders" $p --head
git reset -q --hard "$init_main"
# CI has no .privacy-patterns file: the generic patterns must still work.
reset_repo; mv .privacy-patterns "$work/pp"
commit_file a.txt "log in $real_path\n"
expect 1 "privacy: generic patterns work without .privacy-patterns" $p --head
git reset -q --hard "$init_main"
expect 0 "privacy: clean HEAD without .privacy-patterns" $p --head
printf '# only comments\n\n' > .privacy-patterns
expect 0 "privacy: comments-only .privacy-patterns" $p --head
mv "$work/pp" .privacy-patterns
reset_repo; stage a.txt 'clean\n'
expect 2 "privacy: git grep failure fails closed" broken_git grep $p --staged
reset_repo
expect 2 "privacy: git grep failure fails closed (HEAD)" broken_git grep $p --head
cp .privacy-patterns "$work/pp"; printf '([unclosed\n' >> .privacy-patterns
expect 2 "privacy: invalid personal pattern fails closed" $p --head
cp "$work/pp" .privacy-patterns
if ((EUID != 0)); then
  chmod 000 .privacy-patterns
  expect 2 "privacy: unreadable .privacy-patterns fails closed" $p --head
  chmod 600 .privacy-patterns
fi
reset_repo; commit_file a.txt "$personal\n"
git rm -q a.txt; git commit -q -m "test: remove personal"
expect 0 "privacy: data removed from HEAD passes --head" $p --head
expect 1 "privacy: data still in history fails --history" $p --history
expect 2 "privacy: rev-list failure fails closed" broken_git rev-list $p --history
git reset -q --hard "$init_main"
expect 2 "privacy: corrupt HEAD fails closed" with_broken_head $p --head
expect 2 "privacy: unknown argument" $p --bogus

# --- forbidden-files-check ----------------------------------------------------------------
f=scripts/forbidden-files-check.sh
forbidden_paths=(
  CLAUDE.md CLAUDE.local.md WORKLOG.md .claude/settings.local.json materials/book.pdf
  credentials-prod.json credentials.json id_rsa_backup sub/.env.local .netrc x.p12
  deploy/server.key prod.env deploy_id_ed25519 'docs/é/vault.kdbx' 'my secret.pem'
  $'a\xff/vault.kdbx' $'prod\xff.env'
)
for path in "${forbidden_paths[@]}" build/out.o .privacy-patterns; do
  reset_repo
  if [[ "$path" == .privacy-patterns ]]; then git add -f .privacy-patterns; else stage "$path" 'x\n'; fi
  expect 1 "forbidden: $path is rejected even when force-added" $f --staged
done
# Layer 2 on its own: the built-in list must work even with an empty .gitignore.
reset_repo; : > .gitignore; git add .gitignore; git commit -q -m "test: empty gitignore"
for path in "${forbidden_paths[@]}"; do
  reset_repo; stage "$path" 'x\n'
  expect 1 "forbidden: $path is rejected by the built-in list alone" $f --staged
done
git reset -q --hard "$init_main"
reset_repo; commit_file 'docs/é/vault.kdbx' 'x\n'
expect 1 "forbidden: non-ASCII secret path committed at HEAD" $f --head
git reset -q --hard "$init_main"
for path in examples/core 'examples/core.12345'; do
  reset_repo; stage "$path" 'x\n'
  expect 1 "forbidden: core dump $path is rejected" $f --staged
done
for path in docs/normal.md .claude-plugin/extra.json scripts/new.sh \
            examples/stencil/core.c src/core/engine.c include/core.hpp; do
  reset_repo; stage "$path" 'x\n'
  expect 0 "forbidden: $path is allowed" $f --staged
done
reset_repo; stage lib/foo.so 'x\n'; sed -i '/^\*\.so$/d' .gitignore
expect 2 "forbidden: unstaged .gitignore edit cannot weaken --staged" $f --staged
reset_repo; stage docs/normal.md 'x\n'
expect 2 "forbidden: check-ignore failure fails closed" broken_git check-ignore $f --staged
expect 2 "forbidden: ls-files failure fails closed" broken_git ls-files $f --staged
expect 2 "forbidden: diff failure fails closed" broken_git diff $f --staged
reset_repo
expect 0 "forbidden: clean HEAD" $f --head
expect 2 "forbidden: ls-tree failure fails closed" broken_git ls-tree $f --head
expect 2 "forbidden: corrupt HEAD fails closed" with_broken_head $f --head
expect 2 "forbidden: unknown argument" $f --bogus

# --- empty repository (before the first commit) -------------------------------------------
empty="$work/empty"
git init -q -b main "$empty"
(
  cd "$empty"
  cp -R "$repo/scripts" scripts
  cp "$repo/.gitignore" .gitignore
  printf 'x\n' > CLAUDE.md
  git add -f CLAUDE.md
)
expect 1 "empty repo: forbidden file staged before the first commit" \
  in_dir "$empty" scripts/forbidden-files-check.sh --staged
expect 0 "empty repo: --head with no commits" in_dir "$empty" scripts/forbidden-files-check.sh --head
expect 0 "empty repo: privacy --history with no commits" in_dir "$empty" scripts/privacy-check.sh --history

# --- commit-msg-check ---------------------------------------------------------------------
c=scripts/commit-msg-check.sh
reset_repo
expect 0 "commit-msg: conventional header" $c "$(msg 'feat(openmp): add false-sharing reference')"
expect 0 "commit-msg: breaking-change marker" $c "$(msg 'fix(mpi)!: change halo exchange API')"
expect 0 "commit-msg: .claude-plugin path is allowed" $c "$(msg 'chore: update .claude-plugin manifest')"
expect 0 "commit-msg: the .claude directory name is allowed" \
  $c "$(msg $'fix: skip reserved directories\n\nSkips `.git`, `.claude`, `node_modules` and .claude/rules.')"
expect 1 "commit-msg: claude.ai is still rejected" $c "$(msg $'docs: x\n\nSee claude.ai for details.')"
expect 1 "commit-msg: a capitalized .Claude is still rejected" $c "$(msg $'docs: x\n\nWritten by .Claude here.')"
expect 1 "commit-msg: .claude followed by a word part is still rejected" \
  $c "$(msg $'docs: x\n\nMade with .claude-code tools.')"
expect 1 "commit-msg: .claude does not hide a later mention" \
  $c "$(msg $'docs: x\n\nUpdate .claude/ and thank Claude.')"
expect 1 "commit-msg: non-conventional header" $c "$(msg 'added stuff')"
expect 1 "commit-msg: header over 72 characters" $c "$(msg "feat: $(printf 'x%.0s' {1..70})")"
expect 1 "commit-msg: co-author trailer" $c "$(msg $'feat: x\n\nCo-Authored-By: Someone <a@example.com>')"
expect 1 "commit-msg: assistant mention" $c "$(msg 'docs: written with Claude')"
expect 1 "commit-msg: generated-with line" $c "$(msg $'docs: x\n\nGenerated with some tool')"
expect 1 "commit-msg: robot emoji" $c "$(msg $'docs: x \xf0\x9f\xa4\x96')"
expect 1 "commit-msg: zero-width space inside an attribution" \
  $c "$(msg $'feat: x\n\nCo\xe2\x80\x8b-Authored-By: Cl\xe2\x80\x8baude')"
expect 1 "commit-msg: the hook gives typed messages no @ + zero-width space exception" \
  $c "$(msg $'docs: x\n\nBump <code>@\xe2\x80\x8bplaywright/test</code>')"
expect 0 "commit-msg: comment lines before the header are skipped" \
  $c "$(msg $'# template comment\nfeat: add x')"
expect 1 "commit-msg: attribution in a comment line is still rejected" \
  $c "$(msg $'feat: add x\n\n# Co-Authored-By: Someone <a@example.com>')"
scissors='# ------------------------ >8 ------------------------'
guard_line='# Do not modify or remove the line above.'
expect 0 "commit-msg: git commit -v diff below the scissors block is ignored" \
  $c "$(msg "feat: add x"$'\n'"$scissors"$'\n'"$guard_line"$'\n'"+anthropic and claude in a diff")"
expect 1 "commit-msg: a hand-typed scissors line does not hide text" \
  $c "$(msg "feat: add x"$'\n\n'"$scissors"$'\n'"Co-Authored-By: Someone")"
expect 1 "commit-msg: attribution above the scissors block is rejected" \
  $c "$(msg "feat: add x"$'\n\n'"Generated with a tool"$'\n'"$scissors"$'\n'"$guard_line")"
git config core.commentChar ';'
expect 0 "commit-msg: custom comment character" \
  $c "$(msg $'; comment\nfeat: add x\n; ------------------------ >8 ------------------------\n; Do not modify or remove the line above.\n+claude')"
git config --unset core.commentChar
# A large verbose diff must not break the hook (no SIGPIPE exit 141).
big_diff="$(seq -f '+line of a large diff %g' 1 6000)"
expect 0 "commit-msg: large git commit -v message" \
  $c "$(msg "feat: add x"$'\n'"$scissors"$'\n'"$guard_line"$'\n'"$big_diff")"
expect 0 "commit-msg: valid range" $c --range HEAD
expect 0 "commit-msg: empty range" $c --range HEAD..HEAD
expect 2 "commit-msg: invalid range fails closed" $c --range does-not-exist..HEAD
expect 2 "commit-msg: git log failure fails closed" broken_git log $c --range HEAD
expect 2 "commit-msg: no arguments" $c
expect 2 "commit-msg: --range without a range" $c --range
git commit -q --allow-empty -m "bad message"
expect 1 "commit-msg: bad message in range" $c --range HEAD~1..HEAD
git reset -q --hard "$init_main"
git commit -q --allow-empty --cleanup=verbatim -m $'feat: add x\n\n# Co-Authored-By: Someone <a@example.com>'
expect 1 "commit-msg: verbatim comment attribution is rejected in --range" $c --range HEAD~1..HEAD
git reset -q --hard "$init_main"
# A message far larger than a pipe buffer, with the attribution near the top.
{ printf 'feat: add x\n\nCo-Authored-By: Someone\n\n'; seq -f 'filler %g' 1 40000; } > "$work/big-msg"
git commit -q --allow-empty -F "$work/big-msg"
expect 1 "commit-msg: attribution in a very large message" $c --range HEAD~1..HEAD
git reset -q --hard "$init_main"
# Merge commits: the header rule is skipped, the attribution scan is not.
git switch -q -c side; git commit -q --allow-empty -m "feat: side"; git switch -q main
git merge -q --no-ff side -m "Merge branch 'side'"
expect 0 "commit-msg: clean merge commit" $c --range "$init_main..HEAD"
git reset -q --hard "$init_main"
git merge -q --no-ff side -m $'Merge branch \'side\'\n\nCo-Authored-By: Someone'
expect 1 "commit-msg: attribution in a merge commit" $c --range "$init_main..HEAD"
git reset -q --hard "$init_main"; git branch -q -D side
# GitHub's mention escape (@ + U+200B) in committed messages, as Dependabot writes them.
zw=$'\xe2\x80\x8b'
git commit -q --allow-empty -m "ci(deps): bump x" -m "Bump <code>@${zw}playwright/test</code> to 1.65.0"
expect 0 "commit-msg: GitHub's mention escape is allowed in --range" $c --range HEAD~1..HEAD
git switch -q -c side; git commit -q --allow-empty -m "feat: side"; git switch -q main
git merge -q --no-ff side -m "Merge side" -m "Bump @${zw}types/node"
expect 0 "commit-msg: GitHub's mention escape is allowed in a merge commit" $c --range HEAD~1..HEAD
git reset -q --hard "$init_main"; git branch -q -D side
git commit -q --allow-empty -m "docs: x" -m "ab${zw}cd"
expect 1 "commit-msg: a zero-width space not right after @ is rejected in --range" \
  $c --range HEAD~1..HEAD
assert_output "commit-msg: that rejection names hidden characters" "invisible, bidi"
git reset -q --hard "$init_main"
git commit -q --allow-empty -m "docs: x" -m "see @${zw}${zw}name"
expect 1 "commit-msg: a second zero-width space after the escape is rejected" \
  $c --range HEAD~1..HEAD
assert_output "commit-msg: that rejection names hidden characters too" "invisible, bidi"
git reset -q --hard "$init_main"
git commit -q --allow-empty -m "docs: x" -m "written by @${zw}Claude"
expect 1 "commit-msg: the escape does not hide an attribution" $c --range HEAD~1..HEAD
assert_output "commit-msg: the escaped name is caught by the attribution scan" "AI attribution"
git reset -q --hard "$init_main"

# --- pre-push-guard -----------------------------------------------------------------------
g=scripts/pre-push-guard.sh
zeros=0000000000000000000000000000000000000000
push_input() { # $1 = local sha, $2 = remote ref
  printf 'refs/heads/feat %s %s %s\n' "$1" "$2" "$zeros" > "$work/push"
}
guard() { "$g" < "$work/push"; }
broken_guard() { broken_git "$1" "$g" < "$work/push"; }
reset_repo
push_input "$(git rev-parse HEAD)" refs/heads/feat
expect 0 "pre-push: HEAD of a feature branch on a clean tree" guard
push_input "$(git rev-parse HEAD)" refs/heads/main
expect 1 "pre-push: push to main" guard
git commit -q --allow-empty -m "test: second"
push_input "$(git rev-parse HEAD~1)" refs/heads/feat
expect 1 "pre-push: pushed commit is not HEAD" guard
git reset -q --hard "$init_main"
push_input "$zeros" refs/heads/feat
expect 0 "pre-push: deleting a remote branch" guard
push_input "$(git rev-parse HEAD)" refs/heads/feat
printf 'x\n' > untracked.md
expect 1 "pre-push: untracked file" guard
reset_repo; printf 'changed\n' >> scripts/lib.sh
expect 1 "pre-push: uncommitted change to a tracked file" guard
reset_repo; printf 'changed\n' >> scripts/lib.sh; git add scripts/lib.sh
expect 1 "pre-push: staged but uncommitted change" guard
reset_repo
expect 2 "pre-push: ls-files failure fails closed" broken_guard ls-files
expect 2 "pre-push: rev-parse failure fails closed" broken_guard rev-parse
git tag -a v0.0.0-test -m "test tag"
push_input "$(git rev-parse v0.0.0-test)" refs/tags/v0.0.0-test
expect 0 "pre-push: annotated tag pointing at HEAD" guard
git tag -d v0.0.0-test >/dev/null
push_input "deadbeefdeadbeefdeadbeefdeadbeefdeadbeef" refs/heads/feat
expect 2 "pre-push: unresolvable pushed object fails closed" guard

# --- gitleaks (the pre-commit secret scan) ------------------------------------------------
reset_repo
token="ghp_$(LC_ALL=C tr -dc 'A-Za-z0-9' < /dev/urandom | head -c 36 || true)"
stage leak.txt "token = \"$token\"\n"
expect 1 "gitleaks: random GitHub token in staged file" \
  gitleaks git --staged --no-banner --redact --log-level error .
refute_output "gitleaks: the token is redacted in the output" "$token"
reset_repo; stage ok.txt 'nothing secret here\n'
expect 0 "gitleaks: clean staged file" gitleaks git --staged --no-banner --log-level error .

# --- eval-regex-check.mjs -----------------------------------------------------------------
ev="$work/evalcheck"
er="$repo/scripts/eval-regex-check.mjs"
unsampled() { # $1 = path; writes a regex grader that has no samples
  printf -- '---\ntype: regex\npattern: "unsampled"\n---\n' > "$1"
}
eval_case() { # $1 = case path below evals/; creates the case with a prompt and an llm grader
  mkdir -p "$ev/evals/$1/graders"
  printf 'A prompt.\n' > "$ev/evals/$1/prompt.md"
  printf -- '---\ntype: llm\n---\n\nAny text.\n' > "$ev/evals/$1/graders/judge.md"
}
eval_fixture() { # $1 = frontmatter body of grader c1/r, $2 = samples JSON
  rm -rf "${ev:?}"
  eval_case c1
  printf -- '---\n%b\n---\n' "$1" > "$ev/evals/c1/graders/r.md"
  # Reserved runner directories hold graders that must never be read.
  for d in results/run1 mocks/server; do
    mkdir -p "$ev/evals/$d/graders"
    printf 'x\n' > "$ev/evals/$d/prompt.md"
    unsampled "$ev/evals/$d/graders/r.md"
  done
  printf 'not a case\n' > "$ev/evals/notes.txt"
  printf '%s\n' "$2" > "$ev/samples.json"
}
erc() { node "$er" "$@" "$ev/evals" "$ev/samples.json"; }
regex_word='type: regex\npattern: "\\\\bfoo\\\\b"'
good='{"c1/r": {"pass": ["a foo"], "fail": ["food"]}}'

# Clean suite, grading semantics
eval_fixture "$regex_word" "$good"
expect 0 "eval-regex: samples graded as expected; llm graders, results/ and mocks/ skipped" erc
eval_fixture 'type: regex\npattern: "foo"\nmatch: not_contains' '{"c1/r": {"pass": ["bar"], "fail": ["a foo"]}}'
expect 0 "eval-regex: not_contains inverts the match" erc
eval_fixture 'type: regex\npattern: "o"\nmatch: count:2' '{"c1/r": {"pass": ["foo"], "fail": ["fooo"]}}'
expect 0 "eval-regex: count:N needs exactly N matches" erc
eval_fixture 'type: regex\npattern: "^x"\nflags: im' '{"c1/r": {"pass": ["a\nX"], "fail": ["a x"]}}'
expect 0 "eval-regex: flags are applied" erc
eval_fixture 'type: tool_used\ntool: Skill\ninput_match: "parallel-programming"\nweight: 2' '{}'
expect 0 "eval-regex: non-regex graders need no samples" erc
eval_fixture 'type: tool_used\ntool: Skill\ninput_match: "parallel-programming"\nweight: 2' '{"c1/r": {"pass": ["x"], "fail": ["y"]}}'
expect 1 "eval-regex: samples for a non-regex grader are caught" erc
eval_fixture 'type: llm\nfocus: { source: file, path: src/hist.c }' '{}'
expect 0 "eval-regex: an llm grader may focus on a file" erc

# Violations (exit 1)
eval_fixture "$regex_word" '{"c1/r": {"pass": ["a foo"], "fail": ["foo"]}}'
expect 1 "eval-regex: a wrongly passed fail sample is caught" erc
eval_fixture "$regex_word" '{"c1/r": {"pass": ["food"], "fail": ["bar"]}}'
expect 1 "eval-regex: a wrongly failed pass sample is caught" erc
eval_fixture "$regex_word" '{}'
expect 1 "eval-regex: a regex grader without samples is caught" erc
eval_fixture "$regex_word" '{"c1/r": {"pass": ["a foo"], "fail": []}}'
expect 1 "eval-regex: one-sided samples are caught" erc
eval_fixture "$regex_word" '{"c1/r": {"pass": ["a foo"], "fail": ["food"]}, "c9/gone": {"pass": ["x"], "fail": ["y"]}}'
expect 1 "eval-regex: a stale samples entry is caught" erc
# Discovery follows the runner: dot-named cases and nested groups are cases too.
eval_fixture "$regex_word" "$good"
eval_case .hidden; unsampled "$ev/evals/.hidden/graders/r.md"
expect 1 "eval-regex: a dot-named case is checked" erc
eval_fixture "$regex_word" "$good"
eval_case grp/sub; unsampled "$ev/evals/grp/sub/graders/r.md"
mkdir -p "$ev/evals/grp/graders"
expect 1 "eval-regex: a case nested in a group is checked" erc
eval_fixture "$regex_word" "$good"
eval_case c3; rm "$ev/evals/c3/prompt.md"; printf 'name: c3\n' > "$ev/evals/c3/case.yaml"
unsampled "$ev/evals/c3/graders/r.md"
expect 1 "eval-regex: a case defined by case.yaml is checked" erc

# The check cannot read the suite as the runner would (exit 2)
eval_fixture "$regex_word" "$good"
printf 'name: c1\ngraders:\n  - name: hidden\n    type: regex\n    pattern: "zzz"\n' > "$ev/evals/c1/case.yaml"
expect 2 "eval-regex: graders inside case.yaml fail closed" erc
eval_fixture "$regex_word" "$good"
printf '{name: c1, "graders": [{type: regex, pattern: "zzz"}]}\n' > "$ev/evals/c1/case.yaml"
expect 2 "eval-regex: graders in a case.yaml flow mapping fail closed" erc
eval_fixture 'type: regex\npattern: "(foo"' "$good"
expect 2 "eval-regex: an invalid regex fails closed" erc
eval_fixture 'type: regex\npattern: "foo"\nmatch: fuzzy' "$good"
expect 2 "eval-regex: an unknown match mode fails closed" erc
eval_fixture 'type: regex\npattern: "foo"\ntarget: trace' "$good"
expect 2 "eval-regex: an unsupported target fails closed" erc
eval_fixture 'type: regex\npattern: "foo"\nflags: y' "$good"
expect 2 "eval-regex: an unsupported flag fails closed" erc
eval_fixture 'type: regexp\npattern: "foo"' "$good"
expect 2 "eval-regex: an unknown grader type fails closed" erc
eval_fixture 'type: regex' "$good"
expect 2 "eval-regex: a regex grader without a pattern fails closed" erc
eval_fixture 'type: regex\npattern: ""' "$good"
expect 2 "eval-regex: an empty pattern fails closed" erc
# Frontmatter that YAML could read differently from this check
for fm in \
  'type: regex\npattern: foo' \
  "type: regex\npattern: 'foo'" \
  'type: regex\npattern: &a "foo"' \
  'type: regex\npattern: "foo" ' \
  'type: regex\npattern: "foo"\nflags: i  # comment' \
  'type: regex\npattern: "foo"\n# a comment line' \
  'type: regex\npattern: "foo"\n\nweight: 1' \
  'type: regex\npattern: "foo"\ntype: llm' \
  'type: regex\npattern: "a---b"' \
  'type: regex\npattern: "\\d+"' \
  'type: regex\npattern: "foo"\nfocus: { source: file, path: a.c }' \
  'type: llm\nfocus: { source: file, path: a.c, x: 1 }' \
  'type: llm\nweight: { source: file, path: a.c }' \
  'type: regex\n- pattern foo'; do
  eval_fixture "$fm" "$good"
  expect 2 "eval-regex: ambiguous frontmatter fails closed: $fm" erc
done
eval_fixture "$regex_word" "$good"
printf -- '---\r\ntype: regex\r\npattern: "foo"\r\n---\r\n' > "$ev/evals/c1/graders/r.md"
expect 2 "eval-regex: CR line ends fail closed" erc
eval_fixture "$regex_word" "$good"
printf '\xef\xbb\xbf---\ntype: regex\npattern: "foo"\n---\n' > "$ev/evals/c1/graders/r.md"
expect 2 "eval-regex: a byte order mark fails closed" erc
eval_fixture "$regex_word" "$good"
printf 'type: regex\npattern: "foo"\n' > "$ev/evals/c1/graders/r.md"
expect 2 "eval-regex: a grader without frontmatter fails closed" erc
eval_fixture "$regex_word" "$good"
ln -s "$ev/nowhere" "$ev/evals/c4"
expect 2 "eval-regex: a symbolic link in the suite fails closed" erc
eval_fixture "$regex_word" "$good"
eval_case c2; rm -r "$ev/evals/c2/graders"
expect 2 "eval-regex: a case without graders/ fails closed" erc
eval_fixture "$regex_word" "$good"
rm -r "$ev/evals/c1"
expect 2 "eval-regex: a suite without cases fails closed" erc
eval_fixture "$regex_word" '{"c1/r": '
expect 2 "eval-regex: invalid samples JSON fails closed" erc
eval_fixture "$regex_word" '[]'
expect 2 "eval-regex: a samples file that is not an object fails closed" erc
eval_fixture "$regex_word" '{"c1/r": {"pass": [1], "fail": ["food"]}}'
expect 2 "eval-regex: a non-string sample fails closed" erc
eval_fixture "$regex_word" "$good"
expect 2 "eval-regex: a missing samples file fails closed" node "$er" "$ev/evals" "$ev/nope.json"
expect 2 "eval-regex: a missing evals directory fails closed" node "$er" "$ev/nope" "$ev/samples.json"
expect 2 "eval-regex: too few arguments" node "$er" "$ev/evals"
expect 2 "eval-regex: too many arguments" node "$er" "$ev/evals" "$ev/samples.json" extra

# --tracked: only files git tracks count, as in CI
eval_fixture "$regex_word" "$good"
eval_case c5; unsampled "$ev/evals/c5/graders/r.md"
in_dir "$ev" git init -q
in_dir "$ev" git add evals/c1 samples.json
expect 0 "eval-regex: --tracked ignores an untracked case" in_dir "$ev" node "$er" --tracked evals samples.json
expect 1 "eval-regex: without --tracked the untracked case is checked" \
  in_dir "$ev" node "$er" evals samples.json
in_dir "$ev" git add evals/c5
expect 1 "eval-regex: --tracked checks a tracked case" in_dir "$ev" node "$er" --tracked evals samples.json
rm -rf "$ev/.git"
expect 2 "eval-regex: --tracked outside a git repository fails closed" \
  in_dir "$ev" node "$er" --tracked evals samples.json

# --- check.sh and setup-dev.sh ------------------------------------------------------------
reset_repo
expect 1 "check.sh: a missing required tool" env PATH=/usr/bin:/bin scripts/check.sh
expect 1 "check.sh: git hooks not enabled" scripts/check.sh
setup="$work/setup"
git clone -q "$repo" "$setup"
hooks_path_is_set() { [[ "$(git config --get core.hooksPath)" == .githooks ]]; }
expect 0 "setup-dev: finds the required tools" in_dir "$setup" scripts/setup-dev.sh
expect 0 "setup-dev: enables the hooks" in_dir "$setup" hooks_path_is_set

# --- ci-install-tools.sh: a download with the wrong checksum must not be installed ---------
fake_curl="$work/fake-curl"
mkdir -p "$fake_curl"
cat > "$fake_curl/curl" <<'EOF'
#!/usr/bin/env bash
while (($#)); do
  if [[ "$1" == -o ]]; then printf 'tampered\n' > "$2"; shift; fi
  shift
done
EOF
chmod +x "$fake_curl/curl"
expect 1 "ci-install-tools: checksum mismatch aborts the install" \
  env PATH="$fake_curl:$PATH" scripts/ci-install-tools.sh "$work/ci-bin"
expect 1 "ci-install-tools: nothing is installed after a mismatch" test -e "$work/ci-bin/gitleaks"

# --- git hooks end to end -----------------------------------------------------------------
hooked="$work/hooked"
remote="$work/remote.git"
git clone -q "$repo" "$hooked"
git init -q --bare "$remote"
cp .privacy-patterns "$hooked/.privacy-patterns"
in_hooked() { (cd "$hooked" && "$@"); }
in_hooked git config user.name "Test"
in_hooked git config user.email "test@example.com"
in_hooked git config commit.gpgsign false
in_hooked git config core.hooksPath .githooks
in_hooked git remote set-url origin "$remote"
printf 'x\n' > "$hooked/a.md"; in_hooked git add a.md
expect 1 "hooks: commit on main is blocked" in_hooked git commit -q -m "feat: x"
in_hooked git switch -q -c feat
expect 0 "hooks: clean commit on a branch" in_hooked git commit -q -m "feat: add a"
printf 'x\n' > "$hooked/CLAUDE.md"; in_hooked git add -f CLAUDE.md
expect 1 "hooks: force-added private file is blocked" in_hooked git commit -q -m "feat: add notes"
in_hooked git rm -q --cached CLAUDE.md; rm "$hooked/CLAUDE.md"
printf 'y\n' >> "$hooked/a.md"; in_hooked git add a.md
expect 1 "hooks: non-conventional message is blocked" in_hooked git commit -q -m "added stuff"
printf 'x\xe2\x80\xaey\n' > "$hooked/a.md"
expect 1 "hooks: bidi character via commit -a is blocked" in_hooked git commit -q -a -m "feat: change a"
in_hooked git checkout -q -- a.md
# pre-push runs the guard and then check.sh; replace check.sh with a stub to test the hook.
printf '#!/usr/bin/env bash\nexit 0\n' > "$hooked/scripts/check.sh"
in_hooked git commit -q -a -m "test: stub check script" >/dev/null
expect 0 "hooks: push of the checked-out branch" in_hooked git push -q origin feat
expect 1 "hooks: push to main is blocked" in_hooked git push -q origin feat:main
printf '#!/usr/bin/env bash\nexit 1\n' > "$hooked/scripts/check.sh"
in_hooked git commit -q -a -m "test: failing check script" >/dev/null
expect 1 "hooks: failing check.sh blocks the push" in_hooked git push -q origin feat

# --- skill-description-check -----------------------------------------------------------
f=scripts/skill-description-check.sh
sk="$work/skills"
mkdir -p "$sk"
skill_file() { # $1 = file, $2 = description line (empty string: no description line)
  { echo '---'; echo 'name: demo'; [[ -n "$2" ]] && echo "$2"; echo '---'; echo 'Body.'; } > "$1"
}
d1024="$(printf 'x%.0s' $(seq 1 1024))"
skill_file "$sk/ok.md" "description: Use when testing."
skill_file "$sk/max.md" "description: $d1024"
skill_file "$sk/long.md" "description: ${d1024}y"
skill_file "$sk/none.md" ""
skill_file "$sk/empty.md" "description: "
skill_file "$sk/block.md" "description: >"
printf 'name: demo\ndescription: x\n' > "$sk/nofront.md"
printf -- '---\nname: demo\ndescription: x\n' > "$sk/open.md"
printf -- '---\ndescription: a\ndescription: b\n---\n' > "$sk/twice.md"
expect 0 "description: short description passes" $f "$sk/ok.md"
expect 0 "description: exactly 1024 bytes passes" $f "$sk/max.md"
expect 1 "description: 1025 bytes is rejected" $f "$sk/long.md"
expect 1 "description: missing description is rejected" $f "$sk/none.md"
expect 1 "description: empty description is rejected" $f "$sk/empty.md"
expect 1 "description: one bad file among good ones fails" $f "$sk/ok.md" "$sk/long.md"
expect 2 "description: block scalar fails closed" $f "$sk/block.md"
expect 2 "description: no frontmatter fails closed" $f "$sk/nofront.md"
expect 2 "description: unclosed frontmatter fails closed" $f "$sk/open.md"
expect 2 "description: two description lines fail closed" $f "$sk/twice.md"
expect 2 "description: missing file fails closed" $f "$sk/missing.md"
expect 2 "description: no tracked skill files fails closed" $f
expect 2 "description: ls-files failure fails closed" broken_git ls-files $f
# Forms YAML would read as a longer or different value fail closed (review findings).
printf -- '---\ndescription: short\n  %s\n---\n' "$d1024" > "$sk/cont.md"
printf -- '---\ndescription:  >\n  %s\n---\n' "$d1024" > "$sk/twospace.md"
printf -- '---\ndescription: "%s"\n---\n' "x" > "$sk/quoted.md"
printf -- '---\ndescription: ok\n"description": %s\n---\n' "$d1024" > "$sk/dupkey.md"
printf -- '---\n  description: x\n---\n' > "$sk/indented.md"
printf -- '---\ndescription:\tx\n---\n' > "$sk/tab.md"
printf -- '---\ndescription: ~\n---\n' > "$sk/tilde.md"
printf -- '---\ndescription: null\n---\n' > "$sk/null.md"
printf -- '---\nname: demo\ndescription: last line\n---\n' > "$sk/last.md"
expect 2 "description: continuation line fails closed" $f "$sk/cont.md"
expect 2 "description: block scalar after two spaces fails closed" $f "$sk/twospace.md"
expect 2 "description: quoted value fails closed" $f "$sk/quoted.md"
expect 2 "description: second key in another spelling fails closed" $f "$sk/dupkey.md"
expect 2 "description: indented key fails closed" $f "$sk/indented.md"
expect 2 "description: tab after the colon fails closed" $f "$sk/tab.md"
expect 1 "description: ~ is an empty description" $f "$sk/tilde.md"
expect 1 "description: null is an empty description" $f "$sk/null.md"
expect 0 "description: last frontmatter line passes" $f "$sk/last.md"

echo "test-checks: $passed passed, $failed failed"
((failed == 0))
