# OpenMP data-sharing rules in C and Fortran, checked by comparing addresses across the team.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc and FC=f77, so "?=" would never apply; override on the command line.
CC = gcc
FC = gfortran
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
FFLAGS ?= -O2 -g -Wall -Werror -std=f2018
BUILD ?= build
B = $(abspath $(BUILD))

.PHONY: all test clean
all: $(addprefix $(B)/,scope scope-broken)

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

# The Fortran driver adds the Fortran runtime.
$(B)/scope $(B)/scope-broken: %: %.o $(B)/scope_f.o
	$(FC) -fopenmp $^ -o $@

test: all
	OMP_NUM_THREADS=4 $(B)/scope
	for p in 2 7; do OMP_NUM_THREADS=$$p $(B)/scope >/dev/null; done
	rc=0; OMP_NUM_THREADS=4 $(B)/scope-broken >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1
	test "$$(cat $(B)/err)" = 'FAIL: C: inner loop index declared before the region is shared'
	# One thread cannot tell shared from private.
	rc=0; OMP_NUM_THREADS=1 $(B)/scope >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 2
	grep -qx 'needs at least 2 threads, got 1' $(B)/err
	rc=0; $(B)/scope x 2>$(B)/err || rc=$$?; test $$rc -eq 2; grep -q '^usage: ' $(B)/err

clean:
	rm -rf $(BUILD)
