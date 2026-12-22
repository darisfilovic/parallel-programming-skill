# Spatial hashing: AMR neighbour finding (perfect and compact hash, checked against brute force)
# and a hash sort (checked against qsort). Runs under sanitizers too, because the two classic
# errors here are heap overflows. Timings are printed, not asserted.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# _POSIX_C_SOURCE for clock_gettime under -std=c17.
DEFS = -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))
PROGS = amr_neighbors hash_sort

.PHONY: all test clean
all: $(foreach p,$(PROGS),$(BUILD)/$(p) $(BUILD)/$(p)-san $(BUILD)/$(p)-faults) $(BUILD)/amr_neighbors-broken

$(BUILD)/%: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -fopenmp $< -o $@ -lm

# Test-only builds: sanitizers, allocation fault injection, one wrong neighbour.
$(BUILD)/%-san: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(DEFS) -fopenmp $< -o $@ -lm

$(BUILD)/%-faults: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DHASH_TESTING -fopenmp $< -o $@ -lm

$(BUILD)/amr_neighbors-broken: amr_neighbors.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DHASH_BREAK -fopenmp $< -o $@ -lm

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(3) >/dev/null 2>$(B)/expect.err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/expect.err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/expect.err || { cat $(B)/expect.err; echo "missing $(2): $(3)" >&2; exit 1; }
BRUTE = 'ok: both hashes match the brute-force search'

test: all
	OMP_NUM_THREADS=4 $(B)/amr_neighbors 256 4 | tee $(B)/amr.txt
	grep -q '^ok: both hashes agree' $(B)/amr.txt
	# Small meshes against brute force: one cell, no refinement, deep refinement. "2 2" has 16
	# cells: without spare slots a failed search would never end. "8 4" makes a probe wrap.
	for a in "1 0" "1 8" "2 1" "3 5" "2 2" "8 4" "32 0" "32 4"; do \
	  OMP_NUM_THREADS=3 $(B)/amr_neighbors-san $$a > $(B)/amr.txt || exit 1; \
	  grep -qx $(BRUTE) $(B)/amr.txt || { cat $(B)/amr.txt; echo "no brute-force check: $$a" >&2; exit 1; }; \
	done
	$(call expect_fail,1,'^FAIL: perfect and compact hash differ$$',$(B)/amr_neighbors-broken 8 2)
	for a in "0" "1025" "4 9" "4 -1" "4x" "1024 5" "4 2 1"; do \
	  $(call expect_fail,2,'^usage: ',$(B)/amr_neighbors $$a); done
	for k in 1 2 3 4 5 6 7; do export HASH_FAIL_ALLOC=$$k; \
	  $(call expect_fail,3,'^allocation failed for [0-9]+ cells$$',$(B)/amr_neighbors-faults 8 2); done
	$(B)/hash_sort
	for n in 1 2 3 1000; do $(B)/hash_sort-san $$n >/dev/null || exit 1; done
	for a in "0" "-1" "5x" "67108865" "5 5"; do \
	  $(call expect_fail,2,'^usage: ',$(B)/hash_sort $$a); done
	# Allocation 4 is the table of the first refused input.
	for k in 1 2 3 4; do export HASH_FAIL_ALLOC=$$k; \
	  $(call expect_fail,3,'^allocation failed for ',$(B)/hash_sort-faults 100); done
	$(B)/hash_sort-faults 100 >/dev/null
	$(B)/amr_neighbors-faults 8 2 >/dev/null

clean:
	rm -rf $(BUILD)
