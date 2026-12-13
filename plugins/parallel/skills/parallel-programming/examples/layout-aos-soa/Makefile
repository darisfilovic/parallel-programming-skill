# AoS, SoA and AoSoA timing for one loop that reads two of eight fields. The test checks the
# struct size, the model line, that all layouts give the same result, the bad-argument exits,
# every allocation-failure path and deliberately broken builds. Timings are printed, not
# asserted: shared CI machines are noisy.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
# -fopenmp-simd honors "omp simd" without linking the OpenMP runtime. The reduction clause lets
# the compiler reorder the sums (like -ffast-math would, but only for these loops).
CFLAGS ?= -O2 -g -fopenmp-simd -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
BIN = $(abspath $(BUILD))/layout

.PHONY: all test clean
VARIANTS = $(BUILD)/layout-broken $(BUILD)/layout-nan $(BUILD)/layout-faults
all: $(BUILD)/layout $(VARIANTS)

# _POSIX_C_SOURCE for clock_gettime under -std=c17.
DEFS = -D_POSIX_C_SOURCE=200809L
$(BUILD)/layout: layout.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) $< -o $@ -lm

# Test-only builds: a wrong AoSoA sum, a NaN SoA result, and allocation fault injection.
$(BUILD)/layout-broken: layout.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DLAYOUT_BREAK $< -o $@ -lm

$(BUILD)/layout-nan: layout.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DLAYOUT_BREAK_NAN $< -o $@ -lm

$(BUILD)/layout-faults: layout.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DLAYOUT_TESTING $< -o $@ -lm

B = $(abspath $(BUILD))
# expect_fail CODE MESSAGE CMD...: CMD exits CODE and prints MESSAGE (a grep -E pattern) on
# stderr. Checking the message as well keeps one failure path from passing for another.
expect_fail = $(3) >/dev/null 2>$(B)/expect.err; rc=$$?; \
	test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/expect.err || { cat $(B)/expect.err; echo "missing $(2): $(3)" >&2; exit 1; }
expect_usage = $(call expect_fail,2,'^usage: ',$(1))

test: all
	$(BIN) 8000000 3 > $(BUILD)/out.txt
	cat $(BUILD)/out.txt
	grep -qx 'struct particle: 64 bytes; the loop uses 16 of them' $(BUILD)/out.txt
	grep -qx 'model bytes per particle: AoS 64, SoA 16, AoSoA 16' $(BUILD)/out.txt
	grep -qE '^N 8000000, min of 3 runs: AoS [0-9.]+ ms, SoA [0-9.]+ ms, AoSoA [0-9.]+ ms$$' $(BUILD)/out.txt
	grep -qE '^speedup over AoS: SoA [0-9.]+x, AoSoA [0-9.]+x$$' $(BUILD)/out.txt
	grep -qx 'ok: center of mass x = 0.499500 in all three layouts' $(BUILD)/out.txt
	# Defaults run too.
	$(BIN) >/dev/null
	# Broken builds: a wrong sum and a NaN must both be reported with exit 1.
	$(call expect_fail,1,'^FAIL: results differ',$(B)/layout-broken 8000 1)
	$(call expect_fail,1,'^FAIL: results differ',$(B)/layout-nan 8000 1)
	# Bad arguments exit 2 with the usage line: not a multiple of 8, zero, sign, junk,
	# overflow, repeats out of range, too many arguments, and n x 64 bytes above SIZE_MAX.
	$(call expect_usage,$(BIN) 1001)
	$(call expect_usage,$(BIN) 0)
	$(call expect_usage,$(BIN) -8)
	$(call expect_usage,$(BIN) +8)
	$(call expect_usage,$(BIN) 8x)
	$(call expect_usage,$(BIN) 99999999999999999999999)
	$(call expect_usage,$(BIN) 8 0)
	$(call expect_usage,$(BIN) 8 1001)
	$(call expect_usage,$(BIN) 8 1 1)
	$(call expect_usage,$(BIN) 2305843009213693944 1)
	# Passes the argument check but cannot be allocated: exit 3 with the allocation message.
	$(call expect_fail,3,'^allocation failed for N = 288230376151711736$$',$(BIN) 288230376151711736 1)
	# Each of the ten allocations failing on its own takes the same clean path.
	for k in 1 2 3 4 5 6 7 8 9 10; do \
	  LAYOUT_FAIL_ALLOC=$$k $(B)/layout-faults 64 1 >/dev/null 2>$(B)/fault.err; rc=$$?; \
	  test $$rc -eq 3 || { echo "allocation $$k failing: expected exit 3, got $$rc" >&2; exit 1; }; \
	  grep -qx 'allocation failed for N = 64' $(B)/fault.err || { cat $(B)/fault.err; exit 1; }; \
	done
	# Without a fault the test build runs normally.
	$(B)/layout-faults 64 1 >/dev/null

clean:
	rm -rf $(BUILD)
