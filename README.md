# parallel-programming-skill

A Claude Code plugin that gives Claude expert knowledge of parallel and high-performance
programming:

- C, C++ and Fortran, with Makefile and CMake;
- SIMD vectorization, OpenMP and MPI;
- GPU programming with CUDA, OpenCL and portability layers;
- profiling and performance models.

> **Status:** early development. The skill covers performance models, profiling, data
> layout, parallel algorithms, SIMD, OpenMP, MPI, GPU programming, parallel I/O, batch jobs,
> testing and memory correctness, with examples.

## Install

The plugin name is `parallel`.

On Claude Code 2.1.275 or later:

```text
/plugin install parallel --marketplace darisfilovic/parallel-programming-skill
```

On older versions, add the marketplace first:

```text
/plugin marketplace add darisfilovic/parallel-programming-skill
/plugin install parallel@parallel-programming-skill
```

## Development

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

### Evals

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

## License

[Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attributions.
