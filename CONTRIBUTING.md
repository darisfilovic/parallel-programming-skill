# Contributing

Bug reports are the most useful contribution: a prompt, the code it ran on, and what Claude got wrong.
Please open an issue for those. Report security problems privately, see [SECURITY.md](SECURITY.md).

Pull requests go to `main` from a short branch, in small signed commits. Every code example must
build, run and pass its tests. If a part was not run, say so in the file and in the pull request.

## Development setup

After cloning, enable the git hooks and check the required tools:

```sh
scripts/setup-dev.sh
```

Git only runs hooks from `.githooks/` after this step sets `core.hooksPath`. The hooks block:

- commits to `main`;
- private files, personal data, hidden Unicode and secrets in staged content;
- commit messages that are not Conventional Commits.

Before every push, the `pre-push` hook runs `scripts/check.sh`, the same checks CI runs.
It also builds and tests the skill's examples, so it needs `make`, `gcc`, an MPI
implementation (`mpicc`, `mpiexec`), `valgrind` and `cmake`.

## Evals

The eval suite lives in `plugins/parallel/evals/`, one directory per case. Each case has a
`prompt.md` and graders in `graders/`. Run it locally; each run uses your own model quota, so it
never runs in CI:

```sh
claude plugin eval plugins/parallel                     # all cases, with and without the plugin
claude plugin eval plugins/parallel --case 'mpi-*' --runs 1
```

Results go to `plugins/parallel/evals/results/`, which git ignores.

Regex graders are also checked offline, in `scripts/check.sh` and CI: every regex grader needs
sample answers that must pass and must fail in `tests/eval-regex-samples.json`.

## README images

The PNG files in `docs/images/` are screenshots of the HTML and SVG sources in `docs/images/src/`.
To change one, put the variable font from [Archivo](https://github.com/google/fonts/tree/main/ofl/archivo)
(SIL Open Font License) next to the sources as `Archivo.ttf`, without committing it. Edit the source,
open it in Firefox and take a new screenshot at the size set in its `body` rule.
