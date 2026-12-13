# AoS, SoA and AoSoA timing for one loop that reads two of eight fields. The test checks the
# struct size, the model line, that all layouts give the same result, the bad-argument exits and
# a deliberately broken build. Timings are printed, not asserted: shared CI machines are noisy.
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
all: $(BUILD)/layout $(BUILD)/layout-broken

# _POSIX_C_SOURCE for clock_gettime under -std=c17.
$(BUILD)/layout: layout.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L $< -o $@ -lm

$(BUILD)/layout-broken: layout.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L -DLAYOUT_BREAK $< -o $@ -lm

expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

test: all
	$(BIN) 8000000 3 > $(BUILD)/out.txt
	cat $(BUILD)/out.txt
	grep -qx 'struct particle: 64 bytes; the loop uses 16 of them' $(BUILD)/out.txt
	grep -qx 'model bytes per particle: AoS 64, SoA 16, AoSoA 16' $(BUILD)/out.txt
	grep -qE '^N 8000000, min of 3 runs: AoS [0-9.]+ ms, SoA [0-9.]+ ms, AoSoA [0-9.]+ ms$$' $(BUILD)/out.txt
	grep -qE '^speedup over AoS: SoA [0-9.]+x, AoSoA [0-9.]+x$$' $(BUILD)/out.txt
	grep -qx 'ok: center of mass x = 0.499500 in all three layouts' $(BUILD)/out.txt
	# Defaults run too; the broken build must report the mismatch with exit 1.
	$(call expect_exit,0,$(BIN))
	$(abspath $(BUILD))/layout-broken 8000 1 >/dev/null 2>$(BUILD)/broken.err; rc=$$?; \
	test $$rc -eq 1 || { echo "broken build: expected exit 1, got $$rc" >&2; exit 1; }
	grep -q '^FAIL: results differ' $(BUILD)/broken.err
	# Bad arguments exit 2: not a multiple of 8, zero, sign, junk, overflow, too many repeats.
	$(call expect_exit,2,$(BIN) 1001)
	$(call expect_exit,2,$(BIN) 0)
	$(call expect_exit,2,$(BIN) -8)
	$(call expect_exit,2,$(BIN) +8)
	$(call expect_exit,2,$(BIN) 8x)
	$(call expect_exit,2,$(BIN) 99999999999999999999999)
	$(call expect_exit,2,$(BIN) 8 0)
	$(call expect_exit,2,$(BIN) 8 1001)
	$(call expect_exit,2,$(BIN) 8 1 1)
	# Too large for the argument check (n x 64 bytes would overflow size_t): exit 2.
	$(call expect_exit,2,$(BIN) 2305843009213693944 1)
	# Passes the argument check but cannot be allocated: exit 2 with the allocation message.
	$(BIN) 288230376151711736 1 >/dev/null 2>$(BUILD)/alloc.err; rc=$$?; \
	test $$rc -eq 2 || { echo "huge N: expected exit 2, got $$rc" >&2; exit 1; }
	grep -qx 'allocation failed for N = 288230376151711736' $(BUILD)/alloc.err

clean:
	rm -rf $(BUILD)
