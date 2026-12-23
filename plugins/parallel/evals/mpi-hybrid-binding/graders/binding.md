---
type: llm
weight: 3
---

PASS only if the answer says that `--bind-to core` confines all 8 threads of a rank to one core,
and the corrected job script gives each rank 8 cores (for example `--map-by <object>:PE=8`, or an
equivalent Slurm `--cpus-per-task=8` line). The object must have at least 8 cores: `core:PE=8` is
a FAIL. `--bind-to socket`, `package` or `numa` also passes if the answer says that two ranks then
share the 16 cores of a socket and must not put their threads on the same cores.
