# Triad bandwidth kernel. The tests check correctness, argument handling and the cache-size
# warning; the bandwidth values themselves are hardware dependent and are not asserted.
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
BIN = $(abspath $(BUILD))/triad

.PHONY: all test clean
all: $(BUILD)/triad $(BUILD)/triad-broken

$(BUILD)/triad: triad.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fopenmp $< -o $@

# Same program with one element overwritten after the kernel: its check must fail.
$(BUILD)/triad-broken: triad.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DTRIAD_INJECT_ERROR -fopenmp $< -o $@

# expect_exit CODE CMD...: run CMD, require exit status CODE.
expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

test: $(BUILD)/triad $(BUILD)/triad-broken
	# Arrays far larger than 4x the given cache: no cache warning, verified result.
	OMP_NUM_THREADS=1 $(BIN) 4000000 5 1000000 2>$(BUILD)/big.err | grep -x 'check ok'
	! grep -q 'cache bandwidth' $(BUILD)/big.err
	OMP_NUM_THREADS=4 OMP_PROC_BIND=close OMP_PLACES=cores $(BIN) 4000000 5 1000000 \
		| grep -E '^triad best [0-9]+\.[0-9]+ GB/s  median [0-9]+\.[0-9]+ GB/s'
	# Arrays that fit in a 64 MB cache: the run must warn that it measured the cache.
	# (stderr goes to a file: "| grep -q" could stop reading early and kill the writer.)
	OMP_NUM_THREADS=2 $(BIN) 1000000 5 64000000 >/dev/null 2>$(BUILD)/small.err
	grep -q 'measures cache bandwidth' $(BUILD)/small.err
	# Too few runs are flagged.
	OMP_NUM_THREADS=1 $(BIN) 100000 2 1000 >/dev/null 2>$(BUILD)/few.err
	grep -q 'too few' $(BUILD)/few.err
	# Bad arguments exit 2, not 0 and not a crash.
	$(call expect_exit,2,$(BIN))
	$(call expect_exit,2,$(BIN) abc 5)
	$(call expect_exit,2,$(BIN) 0 5)
	$(call expect_exit,2,$(BIN) -10 5)
	$(call expect_exit,2,$(BIN) 10x 5)
	$(call expect_exit,2,$(BIN) 1000 0)
	$(call expect_exit,2,$(BIN) 1000 5 0)
	$(call expect_exit,2,$(BIN) 9223372036854775807 5)
	$(call expect_exit,2,$(BIN) 99999999999999999999 5)
	$(call expect_exit,2,$(BIN) 1000 5 64 extra)
	# An impossible allocation (160 TB per array, beyond a 47-bit user address space even with
	# memory overcommit) exits 3 instead of crashing.
	$(call expect_exit,3,$(BIN) 20000000000000 5)
	# A wrong result exits 1.
	$(call expect_exit,1,$(abspath $(BUILD))/triad-broken 1000 5 1)

clean:
	rm -rf $(BUILD)
