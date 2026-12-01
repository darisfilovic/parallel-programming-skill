#!/usr/bin/env bash
# Install the pinned check tools into a bin directory, verifying SHA-256 checksums.
# Used by CI (Linux x86_64). Locally, tools come from the OS package manager.
#
# Usage: scripts/ci-install-tools.sh <bin-dir>
#
# Bump a version: update the version AND its sha256 together, using the digest GitHub
# publishes for the release asset; pick releases at least about two weeks old (S-086).
set -euo pipefail

bin_dir="${1:?usage: $0 <bin-dir>}"
mkdir -p "$bin_dir"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

GITLEAKS_VERSION=8.30.1
GITLEAKS_SHA256=551f6fc83ea457d62a0d98237cbad105af8d557003051f41f3e7ca7b3f2470eb
ACTIONLINT_VERSION=1.7.12
ACTIONLINT_SHA256=8aca8db96f1b94770f1b0d72b6dddcb1ebb8123cb3712530b08cc387b349a3d8
TYPOS_VERSION=1.52.2
TYPOS_SHA256=3b13d1291281d39d01822e54035636487a7a0f228e70097899b1e33aeb0e7e93
LYCHEE_VERSION=0.24.2
LYCHEE_SHA256=1f4e0ef7f6554a6ed33dd7ac144fb2e1bbed98598e7af973042fc5cd43951c9a
ZIZMOR_VERSION=1.32.0
ZIZMOR_SHA256=bb110cc765eca9cd7efb2e284a956be5974c60027b0970f16397d86208a9957b

fetch() { # $1 = url, $2 = expected sha256, $3 = output file
  curl --proto '=https' --tlsv1.2 -sSfL --retry 3 -o "$3" "$1"
  echo "$2  $3" | sha256sum --check --quiet -
}

install_tar_binary() { # $1 = url, $2 = sha256, $3 = binary name inside the archive
  local archive="$work/$3.tar.gz" dir="$work/$3"
  fetch "$1" "$2" "$archive"
  mkdir -p "$dir"
  tar -xzf "$archive" -C "$dir"
  install -m 0755 "$(find "$dir" -type f -name "$3" | head -n1)" "$bin_dir/$3"
}

install_tar_binary \
  "https://github.com/gitleaks/gitleaks/releases/download/v${GITLEAKS_VERSION}/gitleaks_${GITLEAKS_VERSION}_linux_x64.tar.gz" \
  "$GITLEAKS_SHA256" gitleaks
install_tar_binary \
  "https://github.com/rhysd/actionlint/releases/download/v${ACTIONLINT_VERSION}/actionlint_${ACTIONLINT_VERSION}_linux_amd64.tar.gz" \
  "$ACTIONLINT_SHA256" actionlint
install_tar_binary \
  "https://github.com/crate-ci/typos/releases/download/v${TYPOS_VERSION}/typos-v${TYPOS_VERSION}-x86_64-unknown-linux-musl.tar.gz" \
  "$TYPOS_SHA256" typos
install_tar_binary \
  "https://github.com/lycheeverse/lychee/releases/download/lychee-v${LYCHEE_VERSION}/lychee-x86_64-unknown-linux-gnu.tar.gz" \
  "$LYCHEE_SHA256" lychee
install_tar_binary \
  "https://github.com/zizmorcore/zizmor/releases/download/v${ZIZMOR_VERSION}/zizmor-x86_64-unknown-linux-gnu.tar.gz" \
  "$ZIZMOR_SHA256" zizmor

# npm tools come from tools/package-lock.json: npm ci installs exactly the locked versions
# and verifies every package (transitive ones included) against its integrity hash.
# Install scripts never run. Bump versions in tools/package.json and regenerate the lock with:
#   (cd tools && npm install --package-lock-only --ignore-scripts)
tools_src="$(cd "$(dirname "$0")/../tools" && pwd)"
npm_dir="$bin_dir/../npm-tools"
rm -rf "$npm_dir"
mkdir -p "$npm_dir"
cp "$tools_src/package.json" "$tools_src/package-lock.json" "$npm_dir/"
(cd "$npm_dir" && npm ci --ignore-scripts --no-audit --no-fund --cache "$work/npm-cache" >/dev/null)
ln -sf "$npm_dir/node_modules/.bin/markdownlint-cli2" "$bin_dir/markdownlint-cli2"
# With --ignore-scripts the claude-code postinstall (which only copies the native binary
# over a placeholder) does not run, so link the platform package's binary directly.
ln -sf "$npm_dir/node_modules/@anthropic-ai/claude-code-linux-x64/claude" "$bin_dir/claude"

echo "ci-install-tools: installed into $bin_dir"
