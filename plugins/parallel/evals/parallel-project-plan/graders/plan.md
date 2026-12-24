---
type: llm
weight: 3
---

PASS only if the plan does all of the following:

- starts with preparation before any parallel code: version control in a shared repository, a
  test suite, memory-correctness checks (Valgrind or sanitizers), and building with more than
  one compiler;
- saves reference ("gold standard") results of the current serial code before changing it, and says
  how later results are compared with them: with a tolerance, at least for sums and other values
  that depend on the order of floating-point operations (asking for identical fields where the
  scheme allows it is also correct);
- profiles the code to find where the time goes before choosing what to parallelize;
- recommends MPI (distributed memory) because users need meshes larger than one node's memory,
  possibly combined with OpenMP or GPUs later, and gives that reason;
- describes an incremental cycle (profile, plan, implement a small step, test, commit) with small
  commits and continuous integration.

A plus, not required: a review process for changes, measuring what the hardware can do (for
example memory bandwidth with STREAM), and checking related mini-apps or benchmarks.
