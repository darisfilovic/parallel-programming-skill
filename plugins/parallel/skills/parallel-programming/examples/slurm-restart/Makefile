# Checkpoint and restart: a run that is interrupted must end with the same bits as one that is not.
# The tests use stand-ins for srun and scontrol. Signal, requeue and restart also ran under a real
# Slurm 26.05, with one rank (that installation had no PMIx for more).
include ../mpi-common.mk
all: $(B)/app

$(B)/app: app.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -D_XOPEN_SOURCE=700 $< -o $@

test-ok:
	rm -f $(B)/a.ckpt $(B)/b.ckpt
	$(call RUN,2) $(B)/app 150 $(B)/a.ckpt | tee $(B)/whole.txt
	# The signal goes to one rank only: all ranks must still stop at the same step.
	$(call RUN,2) $(B)/app 150 $(B)/b.ckpt 20 > $(B)/first.txt & pid=$$!; \
	  for i in $$(seq 300); do grep -q start $(B)/first.txt 2>/dev/null && break; sleep 0.1; done; sleep 0.5; \
	  pkill -USR1 -n -f "^$(B)/app 150 $(B)/b.ckpt" || { echo "no rank to signal" >&2; exit 1; }; \
	  rc=0; wait $$pid || rc=$$?; cat $(B)/first.txt; test $$rc -eq 75
	grep -q '^stopped at step' $(B)/first.txt
	$(call RUN,2) $(B)/app 150 $(B)/b.ckpt | tee $(B)/second.txt
	if grep -q "start at step 0" $(B)/second.txt; then echo "restart ignored the checkpoint" >&2; exit 1; fi
	test "$$(tail -n 1 $(B)/whole.txt)" = "$$(tail -n 1 $(B)/second.txt)"
	cmp $(B)/a.ckpt $(B)/b.ckpt

# job.sh must requeue once after status 75, and never after success, an error or at the limit.
# $(1) = exit status of the application, $(2) = expected status of job.sh, $(3) = expected number of
# scontrol calls, $(4) = more variables. The fake scontrol prints its arguments.
JOB = rc=0; env PATH="$(B)/bin:$$PATH" LAUNCH=env SLURM_JOB_ID=7 APP=exit$(1) CHECKPOINT=$(B)/none $(4) \
	  ./job.sh >$(B)/job.out 2>$(B)/job.err || rc=$$?; \
	calls=$$(awk '/^scontrol requeue 7$$/ { n++ } END { print n + 0 }' $(B)/job.out); \
	test $$rc:$$calls = $(2):$(3) || { echo "app status $(1) $(4): got status:calls $$rc:$$calls" >&2; exit 1; }
test-broken:
	mkdir -p $(B)/bin
	printf '#!/bin/sh\necho "scontrol $$*"\nexit $${SCONTROL_RC:-0}\n' > $(B)/bin/scontrol
	printf '#!/bin/sh\necho "srun $$*"\nshift 2\nexec "$$@"\n' > $(B)/bin/srun
	for s in 0 1 75; do printf '#!/bin/sh\nexit %s\n' $$s > $(B)/bin/exit$$s; done
	chmod +x $(B)/bin/*
	$(call JOB,75,0,1)
	$(call JOB,75,1,1,SCONTROL_RC=1)
	$(call JOB,75,1,0,SLURM_RESTART_COUNT=20)
	grep -q 'restarts used' $(B)/job.err
	$(call JOB,1,1,0)
	grep -q 'not requeued' $(B)/job.err
	$(call JOB,0,0,0,SLURM_RESTART_COUNT=1)
	grep -q '^warning: restart 1 without' $(B)/job.err
	# A first start does not continue from a leftover checkpoint unless asked to; a restart does.
	touch $(B)/old.ckpt
	$(call JOB,0,1,0,CHECKPOINT=$(B)/old.ckpt)
	grep -q 'set RESUME=1' $(B)/job.err
	$(call JOB,0,0,0,CHECKPOINT=$(B)/old.ckpt RESUME=1)
	$(call JOB,75,0,1,CHECKPOINT=$(B)/old.ckpt SLURM_RESTART_COUNT=1)
	# Without LAUNCH the script calls srun, and one rank that exits first must not kill the others.
	$(call JOB,75,0,1,LAUNCH=)
	grep -qx 'srun --kill-on-bad-exit=0 --wait=60 exit75 100000 $(B)/none' $(B)/job.out
	# With B: only the batch shell would get the signal, and it would die without a checkpoint.
	grep -qx '#SBATCH --signal=USR1@120' job.sh
	grep -qx '#SBATCH --requeue' job.sh
	grep -qx '#SBATCH --open-mode=append' job.sh

test-args: $(B)/app
	$(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/app)
	$(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/app 0 $(B)/x.ckpt)
	$(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/app 10x $(B)/x.ckpt)
	head -c 100 /dev/zero > $(B)/bad.ckpt
	$(call expect_fail,1,'FAIL: .* is damaged',$(call RUN,2) $(B)/app 5 $(B)/bad.ckpt)
	# A path that cannot be written fails before the first step, not after the last one.
	$(call expect_fail,1,'^cannot write a checkpoint: ',$(call RUN,2) $(B)/app 5 $(B)/missing/x.ckpt)
	# Damaged copies of a real one: cut off, too long, one byte changed. And another number of ranks.
	$(call RUN,2) $(B)/app 5 $(B)/good.ckpt
	head -c 9000 $(B)/good.ckpt > $(B)/short.ckpt
	{ cat $(B)/good.ckpt; echo; } > $(B)/long.ckpt
	{ head -c 9000 $(B)/good.ckpt; printf '\001'; tail -c +9002 $(B)/good.ckpt; } > $(B)/flip.ckpt
	if cmp -s $(B)/good.ckpt $(B)/flip.ckpt; then echo "no byte was changed" >&2; exit 1; fi
	for f in short long flip; do \
	  $(call expect_fail,1,'FAIL: .* is damaged',$(call RUN,2) $(B)/app 9 $(B)/$$f.ckpt); done
	$(call expect_fail,1,'FAIL: .* is damaged',$(call RUN,1) $(B)/app 9 $(B)/good.ckpt)
	$(call expect_fail,1,'FAIL: the checkpoint is at step 5',$(call RUN,2) $(B)/app 4 $(B)/good.ckpt)
	# A failed write must leave the old checkpoint: a directory blocks the temporary name.
	cat $(B)/good.ckpt > $(B)/keep.ckpt; mkdir -p $(B)/keep.ckpt.tmp
	$(call expect_fail,1,'^cannot write a checkpoint: ',$(call RUN,2) $(B)/app 9 $(B)/keep.ckpt)
	cmp $(B)/good.ckpt $(B)/keep.ckpt
