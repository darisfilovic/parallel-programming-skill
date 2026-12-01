# parallel-programming-skill

A Claude Code plugin that gives Claude expert knowledge of parallel and high-performance
programming:

- C, C++ and Fortran, with Makefile and CMake;
- SIMD vectorization, OpenMP and MPI;
- GPU programming with CUDA, OpenCL and portability layers;
- profiling and performance models.

> **Status:** early development. The skill is a placeholder and does not trigger yet.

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

## License

[Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attributions.
