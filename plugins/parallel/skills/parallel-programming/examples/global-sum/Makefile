# Global sums: accuracy and cost of several methods, and sums that are bitwise identical for any
# number of OpenMP threads or MPI ranks. The test checks the error limits, compares the bits of
# runs with different thread and rank counts, and checks that a fast-math build is rejected and
# really does lose the correction. Timings are printed, not asserted.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CLANG := $(shell $(CC) --version | grep -i clang)
MPICC ?= mpicc
MPIEXEC ?= mpiexec
MPIEXEC_PREFLAGS ?=
# -O3 so that gcc vectorizes the two-sum lanes. No -Ofast or -ffast-math: see sums.h.
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# _POSIX_C_SOURCE for clock_gettime under -std=c17.
DEFS = -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))
comma := ,
RUN = $(MPIEXEC) -n $(1) $(MPIEXEC_PREFLAGS) $(B)/global_sum_mpi

.PHONY: all test clean
all: $(addprefix $(BUILD)/,global_sum global_sum-broken global_sum_mpi global_sum_mpi-broken global_sum-san global_sum-faults global_sum-fast)

$(BUILD)/global_sum: global_sum.c sums.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -fopenmp $< -o $@ -lm

$(BUILD)/global_sum_mpi: global_sum_mpi.c sums.h
	@mkdir -p $(BUILD)
	$(MPICC) $(CFLAGS) $(DEFS) $< -o $@ -lm

$(BUILD)/global_sum-broken: global_sum.c sums.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DSUM_BREAK -fopenmp $< -o $@ -lm

$(BUILD)/global_sum_mpi-broken: global_sum_mpi.c sums.h
	@mkdir -p $(BUILD)
	$(MPICC) $(CFLAGS) $(DEFS) -DSUM_BREAK $< -o $@ -lm

# Test-only builds: sanitizers, allocation fault injection, and fast-math forced through.
$(BUILD)/global_sum-san: global_sum.c sums.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(DEFS) -fopenmp $< -o $@ -lm

$(BUILD)/global_sum-faults: global_sum.c sums.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DSUM_TESTING -fopenmp $< -o $@ -lm

$(BUILD)/global_sum-fast: global_sum.c sums.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -ffast-math -DSUMS_ALLOW_FAST_MATH \
	  $(if $(CLANG),-Wno-nan-infinity-disabled) -fopenmp $< -o $@ -lm

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(3) >/dev/null 2>$(B)/expect.err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/expect.err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/expect.err || { cat $(B)/expect.err; echo "missing $(2): $(3)" >&2; exit 1; }
# same_bits LABEL FILES: the LABEL line is present in every file and has the same bits.
same_bits = test "$$(grep -hoE '^$(1) .*bits .*' $(2) | wc -l)" -eq $(words $(2)) || \
	{ echo "$(1): line missing in $(2)" >&2; exit 1; }; \
	test "$$(grep -hE '^$(1) .*bits ' $(2) | sed 's/.*bits //' | sort -u | wc -l)" -eq 1 || \
	{ grep -H '^$(1) ' $(2) >&2; echo "$(1): bits differ" >&2; exit 1; }

# number_of_bits LABEL FILES: how many different values the LABEL lines have.
number_of_bits = $$(grep -hE '^$(1) .*bits ' $(2) | sed 's/.*bits //' | sort -u | wc -l)

THREADS = 1 2 3 7
RANKS = 1 2 3 5
test: all
	for t in $(THREADS); do OMP_NUM_THREADS=$$t $(B)/global_sum 4194305 > $(B)/omp$$t.txt || exit 1; \
	  grep -qx "threads $$t" $(B)/omp$$t.txt || { echo "not $$t threads" >&2; exit 1; }; done
	cat $(B)/omp1.txt
	$(call same_bits,omp blocks,$(THREADS:%=$(B)/omp%.txt))
	$(call same_bits,cancelling$(comma) omp blocks,$(THREADS:%=$(B)/omp%.txt))
	# The hard data must be hard enough: regrouping a dd sum changes its bits.
	test "$(call number_of_bits,cancelling$(comma) dd (whole|halves),$(B)/omp1.txt)" -eq 2
	grep -qx '1 + 1e100 + 1 - 1e100: plain 0, Kahan 0, Neumaier 2, two-sum 2' $(B)/omp1.txt
	for p in $(RANKS); do $(MPIEXEC) -n $$p $(MPIEXEC_PREFLAGS) $(B)/global_sum_mpi 4194305 \
	  > $(B)/mpi$$p.txt || exit 1; cat $(B)/mpi$$p.txt; \
	  grep -qx "ranks $$p, n 4194305" $(B)/mpi$$p.txt || { echo "not $$p ranks" >&2; exit 1; }; done
	$(call same_bits,fixed blocks,$(RANKS:%=$(B)/mpi%.txt))
	$(call same_bits,cancelling$(comma) fixed blocks,$(RANKS:%=$(B)/mpi%.txt))
	test "$(call number_of_bits,cancelling$(comma) dd reduce,$(B)/mpi1.txt $(B)/mpi2.txt)" -eq 2
	# Fewer elements than blocks, lanes or ranks.
	for n in 1 2 7 8 9 127 128 129 4095 4096 4097; do \
	  OMP_NUM_THREADS=3 $(B)/global_sum-san $$n >/dev/null || exit 1; done
	$(call RUN,3) 2 >/dev/null
	$(call expect_fail,1,'^FAIL: compensated sum is wrong',$(B)/global_sum-broken 1000)
	$(call expect_fail,1,'^FAIL: error above the limit',$(MPIEXEC) -n 2 $(MPIEXEC_PREFLAGS) $(B)/global_sum_mpi-broken 1000)
	$(if $(CLANG),,$(call expect_fail,1,'compensated sums need strict floating point',$(CC) $(CFLAGS) $(DEFS) -funsafe-math-optimizations -fopenmp -c global_sum.c -o $(B)/rejected.o))
	# Fast-math: the header refuses to compile, and a forced build loses the Kahan correction.
	$(call expect_fail,1,'compensated sums need strict floating point',$(CC) $(CFLAGS) $(DEFS) -ffast-math -fopenmp -c global_sum.c -o $(B)/rejected.o)
	$(call expect_fail,1,'compensated sums need strict floating point',$(CC) $(CFLAGS) $(DEFS) -ffinite-math-only -fopenmp -c global_sum.c -o $(B)/rejected.o)
	$(call expect_fail,1,'^FAIL: Kahan error',$(B)/global_sum-fast 4194304)
	# Bad arguments exit 2; each failing allocation exits 3.
	for a in 0 -1 12x 1073741825 99999999999999999999; do \
	  $(call expect_fail,2,'^usage: ',$(B)/global_sum $$a); done
	$(call expect_fail,2,'^usage: ',$(B)/global_sum 1 1)
	$(call expect_fail,2,'^usage: ',$(call RUN,1) 0)
	for k in 1 2; do export SUM_FAIL_ALLOC=$$k; \
	  $(call expect_fail,3,'^allocation failed for N = 64$$',$(B)/global_sum-faults 64); done
	$(B)/global_sum-faults 64 >/dev/null

clean:
	rm -rf $(BUILD)
