# parallel

![Fast and wrong is just wrong. parallel, a Claude Code plugin for C, C++ and Fortran: SIMD, OpenMP,
MPI, GPU.](https://raw.githubusercontent.com/darisfilovic/parallel-programming-skill/main/docs/images/banner.png)

A data race rarely crashes. It prints a number, and the number is wrong.

**parallel** makes Claude Code work like an HPC engineer on C, C++ and Fortran code: prove the result,
find what limits the speed, fix that, then show the time before and after.

## What to ask

- `This solver is too slow. Make it faster on this machine.`
- `The result changes with the number of threads. Why?`
- `This MPI program works on a small grid and hangs on a big one.`
- `Is it worth porting this loop to CUDA?`

Claude loads the skill by itself for such tasks. To load it yourself, type
`/parallel:parallel-programming`.

## What it contains

- One skill with a seven-step method and a list of traps that Claude checks your code against.
- 19 reference guides: OpenMP, MPI, SIMD, GPUs, data layout, roofline, profiling, Slurm, parallel
  files.
- 31 example projects with their own tests.
- 56 eval cases that compare Claude with and without the plugin.

## What it runs and sends

The plugin has no hooks, no MCP servers and no telemetry, and it sends no data anywhere. Claude may
build, run and profile your code, and adapt the example projects, under your normal Claude Code
permissions.

Measurements, images and the source are in the
[GitHub repository](https://github.com/darisfilovic/parallel-programming-skill). Report problems in
its [issues](https://github.com/darisfilovic/parallel-programming-skill/issues).

License: Apache-2.0.
