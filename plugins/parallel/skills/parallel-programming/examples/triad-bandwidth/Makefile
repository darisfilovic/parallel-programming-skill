# Triad bandwidth kernel. The tests check correctness, argument handling, the cache-size
# classification and the internal consistency of the printed rates; the bandwidth values
# themselves are hardware dependent and are not asserted.
# pipefail, so a failing program in front of grep fails the recipe.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
# For a real measurement add -march=native, so the compiler uses the widest vector unit of
# this CPU. It is left out here because CI builds and runs this binary, and a -march=native
# binary can die with "illegal instruction" on another CPU.
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
B = $(abspath $(BUILD))
BIN = $(B)/triad
# Test builds: a wrong first, middle or last element, and no cache-size detection.
VARIANTS = $(BUILD)/triad-bad0 $(BUILD)/triad-bad1 $(BUILD)/triad-bad2 $(BUILD)/triad-nollc

.PHONY: all test clean
all: $(BUILD)/triad $(VARIANTS)

$(BUILD)/triad: triad.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fopenmp $< -o $@

$(BUILD)/triad-bad%: triad.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DTRIAD_INJECT_ERROR=$* -fopenmp $< -o $@

$(BUILD)/triad-nollc: triad.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DTRIAD_NO_LLC_DETECT -fopenmp $< -o $@

# expect_exit CODE CMD...: run CMD, require exit status CODE.
expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }
# Output checks write to files first: "prog | grep -q" could stop reading early and kill the
# writer, and a negated grep would pass on a missing file.
# no_match PATTERN FILE: grep must run and find nothing (exit 1, not 0 and not 2).
no_match = grep -q $(1) $(2); rc=$$?; test $$rc -eq 1 || { echo "unexpected match or grep error ($$rc): $(1) in $(2)" >&2; exit 1; }

test: $(BUILD)/triad $(VARIANTS)
	# Arrays far larger than 4x the given cache: "dram", no cache warning, verified result.
	OMP_NUM_THREADS=1 $(BIN) 4000000 5 1000000 >$(B)/big.out 2>$(B)/big.err
	grep -q -E '  dram$$' $(B)/big.out
	grep -q -x 'check ok' $(B)/big.out
	$(call no_match,'cache bandwidth',$(B)/big.err)
	# Rates are consistent: write-allocate = 32/24 x best, and best >= median.
	OMP_NUM_THREADS=4 OMP_PROC_BIND=close OMP_PLACES=cores $(BIN) 4000000 6 1000000 >$(B)/rates.out
	awk '/^triad best/ { best = $$3; med = $$6; wa = $$11; found = 1 } \
	  END { if (!found || best <= 0 || med <= 0 || best < med) exit 1; \
	        r = wa / best; if (r < 1.32 || r > 1.35) exit 1 }' $(B)/rates.out \
	  || { cat $(B)/rates.out; echo "inconsistent rates" >&2; exit 1; }
	# The 4x rule at its boundary: an 8 MB array is exactly 4x a 2 MB cache (no warning);
	# one byte more cache and it fits (warning, "cache-resident").
	OMP_NUM_THREADS=2 $(BIN) 1000000 5 2000000 >$(B)/edge.out 2>$(B)/edge.err
	grep -q -E '  dram$$' $(B)/edge.out
	$(call no_match,'cache bandwidth',$(B)/edge.err)
	OMP_NUM_THREADS=2 $(BIN) 1000000 5 2000001 >$(B)/small.out 2>$(B)/small.err
	grep -q -E '  cache-resident$$' $(B)/small.out
	grep -q 'measures cache bandwidth' $(B)/small.err
	# Without LLC_BYTES: sysconf (one L3 instance, with a note) or unknown; never silent.
	OMP_NUM_THREADS=1 $(BIN) 100000 5 >$(B)/auto.out 2>$(B)/auto.err
	grep -q -E '\((sysconf, one L3 instance|unknown)\)$$' $(B)/auto.out
	grep -q -E 'one L3 instance|cache size unknown' $(B)/auto.err
	# Detection unavailable: "llc-unknown" on stdout and a warning.
	OMP_NUM_THREADS=1 $(B)/triad-nollc 100000 5 >$(B)/nollc.out 2>$(B)/nollc.err
	grep -q -E '  llc-unknown$$' $(B)/nollc.out
	grep -q 'cache size unknown' $(B)/nollc.err
	# Fewer than 5 runs are flagged, 5 are not.
	OMP_NUM_THREADS=1 $(BIN) 100000 4 1000 >/dev/null 2>$(B)/few.err
	grep -q 'too few' $(B)/few.err
	OMP_NUM_THREADS=1 $(BIN) 100000 5 1000 >/dev/null 2>$(B)/five.err
	$(call no_match,'too few',$(B)/five.err)
	# Bad arguments exit 2, not 0 and not a crash.
	$(call expect_exit,2,$(BIN))
	$(call expect_exit,2,$(BIN) abc 5)
	$(call expect_exit,2,$(BIN) 0 5)
	$(call expect_exit,2,$(BIN) -10 5)
	$(call expect_exit,2,$(BIN) 10x 5)
	$(call expect_exit,2,$(BIN) 1000 0)
	$(call expect_exit,2,$(BIN) 1000 1000001)
	$(call expect_exit,2,$(BIN) 1000 5 0)
	$(call expect_exit,2,$(BIN) 9223372036854775807 5)
	$(call expect_exit,2,$(BIN) 99999999999999999999 5)
	$(call expect_exit,2,$(BIN) 1000 5 64 extra)
	# An impossible allocation (160 TB per array, beyond a 47-bit user address space even with
	# memory overcommit) exits 3 instead of crashing.
	$(call expect_exit,3,$(BIN) 20000000000000 5)
	# Output that cannot be written exits 3.
	$(BIN) 1000 5 1 >/dev/full 2>/dev/null; rc=$$?; test $$rc -eq 3 || { echo "expected exit 3 on /dev/full, got $$rc" >&2; exit 1; }
	# A wrong first, middle or last element exits 1.
	$(call expect_exit,1,$(B)/triad-bad0 1000 5 1)
	$(call expect_exit,1,$(B)/triad-bad1 1000 5 1)
	$(call expect_exit,1,$(B)/triad-bad2 1000 5 1)

clean:
	rm -rf $(BUILD)
