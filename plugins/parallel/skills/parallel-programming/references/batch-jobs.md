# Batch jobs with Slurm, checkpoints and restarts

## Contents

- [Before submitting](#before-submitting)
- [A correct script](#a-correct-script)
- [Binding](#binding)
- [Checkpoint and restart](#checkpoint-and-restart)
- [Dependencies and arrays](#dependencies-and-arrays)
- [Manners on a shared system](#manners-on-a-shared-system)
- [When a job fails](#when-a-job-fails)

## Before submitting

- Read the site's documentation: partitions, accounts, limits, scratch and purge rules differ. Ask
  the user for what you cannot find; do not invent a partition or module name.
- Look first: `sinfo`, `squeue --me`, `scontrol show partition`. Check a script with
  `sbatch --test-only`.
- Estimate time and memory from a short run and the scaling model, then add a margin. A short,
  honest limit starts sooner because the scheduler can fit it into gaps.
- Run a small job in the debug partition before the big one.
- Submitting, cancelling or requeuing on a real cluster spends the user's allocation: ask first.

## A correct script

```bash
#!/usr/bin/env bash
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=4
#SBATCH --cpus-per-task=8
#SBATCH --time=01:00:00
#SBATCH --output=%x-%j.out
set -euo pipefail
export SRUN_CPUS_PER_TASK=$SLURM_CPUS_PER_TASK
export OMP_NUM_THREADS=$SLURM_CPUS_PER_TASK OMP_PLACES=cores OMP_PROC_BIND=close
srun ./app
```

- `#SBATCH` lines after the first command are ignored, and shell variables are not expanded in them.
- Take counts from `SLURM_*` variables, never repeat them by hand.
- `srun` in some versions does not inherit `--cpus-per-task` from `sbatch`; the export above works
  in all.
- Use one of `--mem`, `--mem-per-cpu`, `--mem-per-gpu`. The job is killed above the limit.
- MPI: `srun --mpi=list` shows what Slurm supports. Open MPI 5 or newer needs `pmix` there; if it is
  missing, start with `mpirun` inside the job. Ranks that all report "rank 0 of 1" are this problem.
- Print the versions, modules, host list and git commit at the start of the output.

## Binding

Check it instead of assuming it: `srun --cpu-bind=verbose`, or `OMP_DISPLAY_AFFINITY=true`. Slurm
counts hardware threads as CPUs on many systems: add `--hint=nomultithread` for one thread per core.
See `openmp.md` and `mpi.md` for places and ranks.

## Checkpoint and restart

Adapt `examples/slurm-restart/`. A run longer than the time limit needs all of these:

1. A signal before the limit: `--signal=USR1@120`. It can come up to 60 s early. Without `B:` it
   goes to the job steps, with `B:` only to the batch shell.
2. A handler that only sets a `volatile sig_atomic_t` flag.
3. An agreement: ranks see the signal at different steps, so combine the flags with `MPI_Allreduce`.
   Otherwise some ranks leave the loop and the others hang.
4. An atomic file: write `state.tmp`, `fsync`, then `rename`. Keep the old checkpoint until then.
5. A header with format, step, sizes and rank count, checked when reading. A damaged file is an
   error, not a fresh start. A leftover from another job is not a restart either: stop unless the
   user asked to continue. Test that the path is writable before the first step.
6. A separate exit status for "stopped, continue me". Requeue only on that status, with a limit on
   restarts. A job that requeues itself after any failure loops forever. Start with
   `srun --kill-on-bad-exit=0 --wait=60`: with the site setting `KillOnBadExit=1` the first rank
   that exits with this status gets the others killed, and the step looks failed.
7. `scontrol requeue` keeps the job ID and counts in `SLURM_RESTART_COUNT`; add
   `--open-mode=append`.
8. A test that an interrupted run ends with the same result as an uninterrupted one. Use a problem
   that does not converge, or a lost step stays invisible.

Also write checkpoints at intervals against crashes. Young's estimate of the best interval is
`sqrt(2 x checkpoint time x mean time between failures)`.

## Dependencies and arrays

- `afterok` needs exit code 0. After a time-limit kill the next job never starts: use `afterany` and
  let the program check the state, or requeue. Submit with `--kill-on-invalid-dep=yes` so that such
  jobs vanish.
- Get the ID with `sbatch --parsable`, and stop if it failed.
- Many equal jobs: one array, `--array=0-99%10`, not a loop of `sbatch`. `%10` limits how many run
  at once.
- `srun` returns the highest exit code of the tasks. The script must pass it on (`exit "$rc"`).

## Manners on a shared system

- No computation on login nodes. Compile where the site says so.
- Write to scratch, copy results you need to keep, delete the rest. Parallel filesystems slow down
  when nearly full, and with millions of small files.
- Do not hold interactive nodes idle.

## When a job fails

- Pending: `squeue --me -o '%i %T %r'` shows the reason. `DependencyNeverSatisfied` never resolves.
- Finished: `sacct -j ID --format=JobID,State,ExitCode,Elapsed,MaxRSS` (needs accounting).
  `OUT_OF_MEMORY`, `TIMEOUT` and `FAILED` need different fixes, so do not just resubmit.
- Efficiency: compare used with requested time, cores and memory, and correct the next request.
