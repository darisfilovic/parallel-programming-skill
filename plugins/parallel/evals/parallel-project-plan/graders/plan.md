---
type: llm
weight: 3
---

The plan:

- starts with preparation before any parallel code: version control with a shared repository
  and a review or commit process, a test suite, memory-correctness checks (Valgrind or
  sanitizers), and building with more than one compiler for portability;
- says tests must compare numerical output with a tolerance (or against a stored reference with
  a tolerance), because parallel runs change the order of floating-point operations, and
  recommends saving reference ("gold standard") results from the current serial code first;
- profiles the code and measures what the hardware can do (for example memory bandwidth) before
  choosing what to parallelize;
- recommends MPI (distributed memory) because the users need meshes larger than one node's
  memory, possibly combined with OpenMP or GPUs later, and gives the reason;
- describes an incremental cycle (profile, plan, implement a small step, test, commit) with small
  commits and continuous integration.
