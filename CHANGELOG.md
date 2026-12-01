# Changelog

All notable changes to this project are documented in this file.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Plugin and marketplace manifests with a placeholder `parallel-programming` skill.
- Project infrastructure: license, notice, security policy, git hooks, local check script and CI.
- Regression tests for the check scripts, including their failure modes.
- `scripts/setup-dev.sh` to enable the git hooks in a fresh clone.

### Fixed

- The hidden-Unicode, privacy, forbidden-file and commit-message checks fail closed: a scan
  error is now a failure instead of a clean result.
- The staged scans read the index instead of the working tree.
- The privacy allowlist is applied per match, so an allowed placeholder no longer hides real
  data on the same line.
- Every gitignored path is rejected, even when force-added.
- CI installs every tool with integrity verification: SHA-256 for release binaries, and a
  committed npm lockfile.
