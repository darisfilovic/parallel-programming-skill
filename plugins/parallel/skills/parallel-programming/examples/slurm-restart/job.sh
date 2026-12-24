#!/usr/bin/env bash
#SBATCH --job-name=restart
#SBATCH --nodes=1
#SBATCH --ntasks=2
#SBATCH --time=00:10:00
#SBATCH --signal=USR1@120
#SBATCH --requeue
#SBATCH --open-mode=append
#SBATCH --output=%x-%j.out
# USR1 goes to the job steps (not to this shell) 120 s, up to 180 s, before the limit. The margin must
# cover one step plus the checkpoint. A requeued job keeps its ID, so nothing is submitted twice.
set -euo pipefail

app=${APP:-./app}
steps=${STEPS:-100000}
checkpoint=${CHECKPOINT:-state.ckpt}
max_restarts=${MAX_RESTARTS:-20}

# One variable for both: srun does not take --cpus-per-task from sbatch in every Slurm version.
export SRUN_CPUS_PER_TASK=${SLURM_CPUS_PER_TASK:-1}
export OMP_NUM_THREADS=$SRUN_CPUS_PER_TASK

if ((${SLURM_RESTART_COUNT:-0} > 0)) && [[ ! -e "$checkpoint" ]]; then
  echo "warning: restart $SLURM_RESTART_COUNT without $checkpoint, starting from the beginning" >&2
fi
# A leftover of an earlier job would silently replace the new start values.
if ((${SLURM_RESTART_COUNT:-0} == 0)) && [[ -e "$checkpoint" && "${RESUME:-0}" != 1 ]]; then
  echo "$checkpoint exists: set RESUME=1 to continue from it, or move it away" >&2
  exit 1
fi

# All ranks exit with 75. Where the site sets KillOnBadExit=1, the first one would get the others
# killed, and the step would look failed. --wait still ends a step whose ranks hang after a crash.
launch=(srun --kill-on-bad-exit=0 --wait=60)
if [[ -n "${LAUNCH:-}" ]]; then read -ra launch <<<"$LAUNCH"; fi

rc=0
"${launch[@]}" "$app" "$steps" "$checkpoint" ${STEP_MS:+"$STEP_MS"} || rc=$?
case $rc in
0) echo "done after ${SLURM_RESTART_COUNT:-0} restarts" ;;
75)
  if ((${SLURM_RESTART_COUNT:-0} >= max_restarts)); then
    echo "stopped: $max_restarts restarts used" >&2
    exit 1
  fi
  echo "requeue"
  scontrol requeue "$SLURM_JOB_ID" || exit 1
  ;;
*)
  # Never resubmit after an error: the job would fail again, forever.
  echo "failed with status $rc, not requeued" >&2
  exit "$rc"
  ;;
esac
