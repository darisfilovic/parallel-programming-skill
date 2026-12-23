# MPI plus OpenMP stencil with overlapped communication, compared with a serial run.
include ../mpi-common.mk
# The comparison is exact, so keep fused multiply-add from rounding one version differently.
OPTS = -fopenmp -ffp-contract=off
all: $(addprefix $(B)/hybrid,-ok -broken -nothreads -multiple)

$(B)/hybrid-ok: hybrid.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(OPTS) $< -o $@

$(B)/hybrid-broken: hybrid.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(OPTS) -DHYBRID_BREAK $< -o $@

$(B)/hybrid-nothreads: hybrid.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(OPTS) -DHYBRID_NO_THREADS $< -o $@

$(B)/hybrid-multiple: hybrid.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(OPTS) -DHYBRID_MULTIPLE $< -o $@

# "ranks threads arguments": one row per rank, one row in total, odd and even iteration counts.
CASES = "1 3 1 9 5" "2 2 40 33 20" "3 2 3 8 7" "3 3 50 41 11" "4 1 9 5 4"
expect_team_1 = out="$$($(1))"; echo "$$out"; grep -q "^ok: 2 ranks, 1 threads," <<<"$$out"
test-ok:
	for c in $(CASES); do set -- $$c; p=$$1; t=$$2; shift 2; \
	  out="$$(OMP_NUM_THREADS=$$t $(call RUN,$$p) $(B)/hybrid-ok "$$@")" || { echo "failed: $$c" >&2; exit 1; }; \
	  echo "$$out"; grep -q "^ok: $$p ranks, $$t threads," <<<"$$out" || { echo "wrong team: $$c" >&2; exit 1; }; done
	$(call RUN,1) $(B)/hybrid-multiple 5 5 1

test-broken:
	# The program must report the real team, or a serial run would pass as a threaded one.
	$(call expect_team_1,OMP_THREAD_LIMIT=1 OMP_NUM_THREADS=3 $(call RUN,2) $(B)/hybrid-ok 8 8 2)
	$(call expect_fail,1,'FAIL: differs from the serial result',OMP_NUM_THREADS=2 $(call RUN,2) $(B)/hybrid-broken 20 20 5)
	$(call expect_fail,4,'does not support MPI_THREAD_FUNNELED',$(call RUN,1) $(B)/hybrid-nothreads 5 5 1)

test-args:
	for a in "" "5 5" "0 5 1" "5 5 1x" "1 5 1"; do \
	  $(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/hybrid-ok $$a); done
