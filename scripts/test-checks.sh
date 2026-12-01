#!/usr/bin/env bash
# Regression tests for the check scripts, including their failure modes.
#
# Each case states the exit status it expects:
#   0  clean input passes
#   1  a planted violation is caught
#   2  a broken scan (simulated git failure, bad pattern) fails closed
#
# Runs in a throwaway repository under a temp dir and never touches the real repository.
# Usage: scripts/test-checks.sh
set -euo pipefail

src="$(git rev-parse --show-toplevel)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# --- Throwaway repository, isolated from the user's git configuration -------------------
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
repo="$work/repo"
mkdir -p "$repo/scripts"
for script in lib.sh hidden-unicode-check.sh privacy-check.sh forbidden-files-check.sh \
              commit-msg-check.sh pre-push-guard.sh; do
  cp "$src/scripts/$script" "$repo/scripts/$script"
done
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
real_mac_path="/Us""ers/alice/Desktop"
real_email="bob${at}corp.io"
fake_noreply_email="a${at}usersxnoreplyxgithub.com"

printf '%s\n' '# test personal pattern' "$personal" > .privacy-patterns # gitignored
git add .gitignore scripts
git commit -q -m "chore: init"

# A git wrapper that fails one chosen subcommand, to test fail-closed behavior.
shim="$work/shim"
mkdir -p "$shim"
real_git="$(command -v git)"
cat > "$shim/git" <<EOF
#!/usr/bin/env bash
if [[ -n "\${FAIL_GIT_SUBCMD:-}" && "\${1:-}" == "\$FAIL_GIT_SUBCMD" ]]; then
  echo "shim: simulated failure of git \$1" >&2
  exit 2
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
reset_repo() { # back to the initial commit, keeping the gitignored pattern file
  git reset -q --hard
  git clean -q -f -d -x -e .privacy-patterns
}
stage() { # $1 = path, $2 = content (printf format)
  mkdir -p "$(dirname "$1")"
  # shellcheck disable=SC2059 # the content is a printf format on purpose (escapes)
  printf "$2" > "$1"
  git add -f -- "$1"
}
msg() { # $1 = commit message; prints the path of a message file
  printf '%s\n' "$1" > "$work/msg"
  echo "$work/msg"
}

# --- hidden-unicode-check -----------------------------------------------------------------
u=scripts/hidden-unicode-check.sh
reset_repo; stage a.md 'clean text\n'
expect 0 "unicode: clean staged file" $u --staged
reset_repo; stage a.md 'a\xe2\x80\x8bb\n'
expect 1 "unicode: staged zero-width space" $u --staged
reset_repo; stage a.md 'x\xe2\x80\xaey\n'
expect 1 "unicode: staged bidi override" $u --staged
reset_repo; stage a.md 'bell\x07\n'
expect 1 "unicode: staged control character" $u --staged
reset_repo; stage a.md 'a\xe2\x80\x8bb\n'; printf 'ab\n' > a.md
expect 1 "unicode: hidden char in index, clean working tree" $u --staged
reset_repo; stage a.md 'clean\n'; printf 'a\xe2\x80\x8bb\n' > a.md
expect 0 "unicode: clean index, dirty working tree" $u --staged
reset_repo; stage a.md 'a\xe2\x80\x8bb\n'; git commit -q -m "test: hidden"
expect 1 "unicode: hidden char committed at HEAD" $u --head
git reset -q --hard HEAD~1
reset_repo; stage a.md 'clean\n'
reset_repo; stage .gitattributes '*.md binary\n'; stage a.md 'a\xe2\x80\x8bb\n'
expect 1 "unicode: .gitattributes binary does not hide a file" $u --staged
reset_repo; stage a.md '\x00\nx\xe2\x80\xaey\n'
expect 1 "unicode: a NUL byte does not hide a file" $u --staged
reset_repo; stage logo.png 'a\xe2\x80\x8bb\n'
expect 0 "unicode: listed binary formats are excluded" $u --staged
reset_repo; stage a.md 'clean\n'
expect 2 "unicode: git grep failure fails closed" broken_git grep $u --staged
expect 2 "unicode: git grep failure fails closed (HEAD)" broken_git grep $u --head

# --- privacy-check ------------------------------------------------------------------------
p=scripts/privacy-check.sh
reset_repo; stage a.txt 'nothing personal\n'
expect 0 "privacy: clean staged file" $p --staged
reset_repo; stage a.txt "built by $personal\n"
expect 1 "privacy: personal pattern" $p --staged
reset_repo; stage a.txt "log in $real_path\n"
expect 1 "privacy: home path" $p --staged
reset_repo; stage a.txt "open $real_mac_path\n"
expect 1 "privacy: macOS home path" $p --staged
reset_repo; stage a.txt "contact $real_email\n"
expect 1 "privacy: email address" $p --staged
reset_repo; stage a.txt 'see /home/user/x, /Users/user/y, a@example.com, noreply@github.com\n'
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
reset_repo; stage a.txt 'clean\n'
expect 2 "privacy: git grep failure fails closed" broken_git grep $p --staged
reset_repo; cp .privacy-patterns "$work/pp"; printf '([unclosed\n' >> .privacy-patterns
expect 2 "privacy: invalid personal pattern fails closed" $p --head
cp "$work/pp" .privacy-patterns
reset_repo; stage a.txt "$personal\n"; git commit -q -m "test: personal"
git rm -q a.txt; git commit -q -m "test: remove personal"
expect 0 "privacy: data removed from HEAD passes --head" $p --head
expect 1 "privacy: data still in history fails --history" $p --history
expect 2 "privacy: rev-list failure fails closed" broken_git rev-list $p --history
git reset -q --hard HEAD~2

# --- forbidden-files-check ----------------------------------------------------------------
f=scripts/forbidden-files-check.sh
for path in CLAUDE.md WORKLOG.md .claude/settings.local.json materials/book.pdf \
            .privacy-patterns credentials-prod.json id_rsa_backup sub/.env.local \
            deploy/server.key build/out.o prod.env deploy_id_ed25519 'docs/é/vault.kdbx' \
            'my secret.pem'; do
  reset_repo
  if [[ "$path" == .privacy-patterns ]]; then git add -f .privacy-patterns; else stage "$path" 'x\n'; fi
  expect 1 "forbidden: $path is rejected even when force-added" $f --staged
done
reset_repo; stage 'docs/é/vault.kdbx' 'x\n'; git commit -q -m "test: secret"
expect 1 "forbidden: non-ASCII secret path committed at HEAD" $f --head
git reset -q --hard HEAD~1
for path in examples/core 'examples/core.12345'; do
  reset_repo; stage "$path" 'x\n'
  expect 1 "forbidden: core dump $path is rejected" $f --staged
done
for path in docs/normal.md .claude-plugin/extra.json scripts/new.sh \
            examples/stencil/core.c src/core/engine.c include/core.hpp; do
  reset_repo; stage "$path" 'x\n'
  expect 0 "forbidden: $path is allowed" $f --staged
done
reset_repo; stage docs/normal.md 'x\n'
expect 2 "forbidden: check-ignore failure fails closed" broken_git check-ignore $f --staged
expect 2 "forbidden: ls-files failure fails closed" broken_git ls-files $f --staged

# --- commit-msg-check ---------------------------------------------------------------------
c=scripts/commit-msg-check.sh
reset_repo
expect 0 "commit-msg: conventional header" $c "$(msg 'feat(openmp): add false-sharing reference')"
expect 0 "commit-msg: breaking-change marker" $c "$(msg 'fix(mpi)!: change halo exchange API')"
expect 0 "commit-msg: .claude-plugin path is allowed" $c "$(msg 'chore: update .claude-plugin manifest')"
expect 1 "commit-msg: non-conventional header" $c "$(msg 'added stuff')"
expect 1 "commit-msg: header over 72 characters" $c "$(msg "feat: $(printf 'x%.0s' {1..70})")"
expect 1 "commit-msg: co-author trailer" $c "$(msg $'feat: x\n\nCo-Authored-By: Someone <a@example.com>')"
expect 1 "commit-msg: assistant mention" $c "$(msg 'docs: written with Claude')"
expect 1 "commit-msg: generated-with line" $c "$(msg $'docs: x\n\nGenerated with some tool')"
expect 0 "commit-msg: valid range" $c --range HEAD
expect 2 "commit-msg: invalid range fails closed" $c --range does-not-exist..HEAD
git commit -q --allow-empty -m "bad message"
expect 1 "commit-msg: bad message in range" $c --range HEAD~1..HEAD
git reset -q --hard HEAD~1
scissors='# ------------------------ >8 ------------------------'
expect 0 "commit-msg: comment lines before the header are skipped" \
  $c "$(msg $'# template comment\nfeat: add x')"
expect 1 "commit-msg: attribution in a comment line is still rejected" \
  $c "$(msg $'feat: add x\n\n# Co-Authored-By: Someone <a@example.com>')"
expect 0 "commit-msg: verbose diff below the scissors line is ignored" \
  $c "$(msg "feat: add x"$'\n'"$scissors"$'\n'"+anthropic and claude in a diff line")"
expect 1 "commit-msg: attribution above the scissors line is rejected" \
  $c "$(msg "feat: add x"$'\n\n'"Generated with a tool"$'\n'"$scissors")"
git commit -q --allow-empty --cleanup=verbatim -m $'feat: add x\n\n# Co-Authored-By: Someone <a@example.com>'
expect 1 "commit-msg: verbatim comment attribution is rejected in --range" $c --range HEAD~1..HEAD
git reset -q --hard HEAD~1

# --- pre-push-guard -----------------------------------------------------------------------
g=scripts/pre-push-guard.sh
zeros=0000000000000000000000000000000000000000
push_input() { # $1 = local sha, $2 = remote ref
  printf 'refs/heads/feat %s %s %s\n' "$1" "$2" "$zeros" > "$work/push"
}
guard() { "$g" < "$work/push"; }
reset_repo
push_input "$(git rev-parse HEAD)" refs/heads/feat
expect 0 "pre-push: HEAD of a feature branch on a clean tree" guard
push_input "$(git rev-parse HEAD)" refs/heads/main
expect 1 "pre-push: push to main" guard
git commit -q --allow-empty -m "test: second"
push_input "$(git rev-parse HEAD~1)" refs/heads/feat
expect 1 "pre-push: pushed commit is not HEAD" guard
git reset -q --hard HEAD~1
push_input "$zeros" refs/heads/feat
expect 0 "pre-push: deleting a remote branch" guard
push_input "$(git rev-parse HEAD)" refs/heads/feat
printf 'x\n' > untracked.md
expect 1 "pre-push: untracked file" guard
reset_repo; printf 'changed\n' >> scripts/lib.sh
expect 1 "pre-push: uncommitted change to a tracked file" guard
reset_repo; git tag -a v0.0.0-test -m "test tag"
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
reset_repo; stage ok.txt 'nothing secret here\n'
expect 0 "gitleaks: clean staged file" gitleaks git --staged --no-banner --log-level error .

echo "test-checks: $passed passed, $failed failed"
((failed == 0))
