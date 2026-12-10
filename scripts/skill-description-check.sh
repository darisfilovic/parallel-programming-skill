#!/usr/bin/env bash
# Fail if a skill's description is missing, empty or longer than the Agent Skills limit of
# 1024 characters. `claude plugin validate` does not check the length.
#
# Usage: scripts/skill-description-check.sh [SKILL.md ...]
#   With no arguments, checks every tracked plugins/*/skills/*/SKILL.md.
#
# The length is counted in bytes, which equals characters for ASCII and is stricter for
# anything else. Only a one-line `description:` value is understood; a YAML block scalar
# (`>` or `|`) or a frontmatter the script cannot read is an error, not a pass.
#
# Exit status: 0 clean, 1 a description is missing, empty or too long, 2 the check itself
# failed (fail closed).
set -euo pipefail
export LC_ALL=C

max=1024
root="$(git rev-parse --show-toplevel)" || { echo "${0##*/}: not inside a git repository; refusing to pass" >&2; exit 2; }
cd "$root"

fail() { echo "skill-description-check: $*; refusing to pass" >&2; exit 2; }

files=()
if (($# > 0)); then
  files=("$@")
else
  list="$(git ls-files -- 'plugins/*/skills/*/SKILL.md')" || fail "cannot list skill files"
  while IFS= read -r f; do
    [[ -n "$f" ]] && files+=("$f")
  done <<< "$list"
fi
((${#files[@]} > 0)) || fail "no SKILL.md files found"

bad=0
for f in "${files[@]}"; do
  [[ -f "$f" && -r "$f" ]] || fail "$f: cannot read"
  # The frontmatter is the block between the first line "---" and the next "---".
  first="$(head -n 1 -- "$f")" || fail "$f: cannot read"
  [[ "$first" == "---" ]] || fail "$f: no frontmatter"
  front="$(awk 'NR == 1 { next } /^---$/ { done = 1; exit } { print } END { if (!done) exit 3 }' "$f")" \
    || fail "$f: frontmatter is not closed"
  # Every spelling of the key (indented, quoted, spaces before the colon) counts, so a second
  # description cannot hide from the strict match below. grep -c: 1 means no match, 2 error.
  status=0
  desc_lines="$(grep -c -E "^[[:space:]]*[\"']?description[\"']?[[:space:]]*:" <<< "$front")" || status=$?
  ((status <= 1)) || fail "$f: cannot search the frontmatter"
  if [[ "$desc_lines" == 0 ]]; then
    echo "skill-description-check: $f: no description" >&2
    bad=1
    continue
  fi
  [[ "$desc_lines" == 1 ]] || fail "$f: more than one description key"
  # Only one form is understood: "description:" at the start of the line, then nothing or
  # one space and a plain, unquoted value on that line alone. Anything YAML could read as
  # longer (block scalars, quotes, continuation lines, other spacing) is an error.
  line="$(awk '/^description:/ { print; getline nxt; print nxt; exit }' <<< "$front")" \
    || fail "$f: cannot read the description"
  value="${line%%$'\n'*}"
  next=""
  [[ "$line" == *$'\n'* ]] && next="${line#*$'\n'}"
  [[ "$next" == [[:space:]]* ]] && fail "$f: the description continues on the next line"
  if [[ "$value" =~ ^description:[[:space:]]*$ ]]; then
    value=""
  elif [[ "$value" =~ ^description:\ ([^[:space:]\"\'\>\|].*)$ ]]; then
    value="${BASH_REMATCH[1]}"
  else
    fail "$f: description is not a plain one-line value after 'description: '"
  fi
  if [[ -z "$value" || "$value" == "~" || "$value" == "null" ]]; then
    echo "skill-description-check: $f: empty description" >&2
    bad=1
  elif ((${#value} > max)); then
    echo "skill-description-check: $f: description is ${#value} bytes, limit $max" >&2
    bad=1
  fi
done
if ((bad)); then
  exit 1
fi
echo "skill-description-check: OK (${#files[@]} file(s))"
