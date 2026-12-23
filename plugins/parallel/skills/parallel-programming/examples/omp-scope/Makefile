# OpenMP data-sharing rules in C and Fortran, checked by comparing addresses across the team.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc and FC=f77, so "?=" would never apply; override on the command line.
CC = gcc
FC = gfortran
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
FFLAGS ?= -O2 -g -Wall -Werror -std=f2018
SAN = -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
BUILD ?= build
B = $(abspath $(BUILD))
# A lost barrier can hang; the timeout turns that into a failure.
RUN = timeout 60 env
comma := ,

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(RUN) $(3) >/dev/null 2>$(B)/err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/err || { cat $(B)/err; echo "missing $(2): $(3)" >&2; exit 1; }

.PHONY: all test clean
all: $(addprefix $(B)/,scope scope-san scope-broken)

# -J puts the module file into the build directory.
$(B)/scope_f.o: scope_f.f90
	@mkdir -p $(B)
	$(FC) $(FFLAGS) -fopenmp -J $(B) -c $< -o $@

$(B)/scope.o: scope.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -fopenmp -c $< -o $@

# Test-only build that expects an inner loop index to be private.
$(B)/scope-broken.o: scope.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -DSCOPE_BREAK -fopenmp -c $< -o $@

# The sanitizer build finds a leaked block and more threads than the address table holds.
$(B)/scope-san: scope.c $(B)/scope_f.o
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(SAN) -fopenmp -c scope.c -o $@.o
	$(FC) $(SAN) -fopenmp $@.o $(B)/scope_f.o -o $@

# The Fortran driver adds the Fortran runtime.
$(B)/scope $(B)/scope-broken: %: %.o $(B)/scope_f.o
	$(FC) -fopenmp $^ -o $@

test: all
	$(RUN) OMP_NUM_THREADS=4 $(B)/scope | tee $(B)/out.txt
	# 8 rules for C and 5 for Fortran.
	test "$$(grep -cE '^C: .* (shared|private)$$' $(B)/out.txt)" -eq 8
	test "$$(grep -cE '^Fortran: .* (shared|private)$$' $(B)/out.txt)" -eq 5
	for p in 4 100; do $(RUN) OMP_NUM_THREADS=$$p $(B)/scope-san >/dev/null; done
	for p in 2 7; do $(RUN) OMP_NUM_THREADS=$$p $(B)/scope >/dev/null; done
	$(call expect_fail,1,'^FAIL: C: inner loop index declared before the region is shared$$',OMP_NUM_THREADS=4 $(B)/scope-broken)
	grep -qx 'FAIL: test: partly shared is mixed' $(B)/err
	test "$$(wc -l < $(B)/err)" -eq 2
	# One thread cannot tell shared from private.
	$(call expect_fail,2,'^needs at least 2 threads$(comma) got 1$$',OMP_NUM_THREADS=1 $(B)/scope)
	$(call expect_fail,2,'^usage: ',$(B)/scope x)

clean:
	rm -rf $(BUILD)
