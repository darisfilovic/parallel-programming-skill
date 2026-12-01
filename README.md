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

## License

[Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attributions.
