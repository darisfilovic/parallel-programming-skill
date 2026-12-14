# Cache conflict misses: column sums with a power-of-two leading dimension, padded, and with the
# loops interchanged. The test checks that the three versions agree, their total, the output
# format, the bad-argument exits, every allocation-failure path and deliberately broken builds.
# Timings are printed, not asserted.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
BIN = $(abspath $(BUILD))/conflict

.PHONY: all test clean
VARIANTS = $(BUILD)/conflict-broken $(BUILD)/conflict-broken-row $(BUILD)/conflict-faults
all: $(BUILD)/conflict $(VARIANTS)

# _POSIX_C_SOURCE for clock_gettime under -std=c17.
DEFS = -D_POSIX_C_SOURCE=200809L
$(BUILD)/conflict: conflict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) $< -o $@ -lm

# Test-only builds: a wrong padded matrix, a wrong row-order sum, allocation fault injection.
$(BUILD)/conflict-broken: conflict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DCONFLICT_BREAK $< -o $@ -lm

$(BUILD)/conflict-broken-row: conflict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DCONFLICT_BREAK_ROW $< -o $@ -lm

$(BUILD)/conflict-faults: conflict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DCONFLICT_TESTING $< -o $@ -lm

B = $(abspath $(BUILD))
# expect_fail CODE MESSAGE CMD...: CMD exits CODE and prints MESSAGE (a grep -E pattern) on
# stderr. Checking the message as well keeps one failure path from passing for another.
expect_fail = $(3) >/dev/null 2>$(B)/expect.err; rc=$$?; \
	test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/expect.err || { cat $(B)/expect.err; echo "missing $(2): $(3)" >&2; exit 1; }
expect_usage = $(call expect_fail,2,'^usage: ',$(1))
DIFFER = '^FAIL: column sums differ between the three versions$$'

test: all
	$(BIN) 4096 2 > $(BUILD)/out.txt
	cat $(BUILD)/out.txt
	grep -qx 'n 4096, stride 32768 bytes, min of 2 runs' $(BUILD)/out.txt
	grep -qE '^column order, ld 4096: [0-9.]+ ms$$' $(BUILD)/out.txt
	grep -qE '^column order, ld 4104: [0-9.]+ ms \([0-9.]+x faster\)$$' $(BUILD)/out.txt
	grep -qE '^row order,    ld 4096: [0-9.]+ ms \([0-9.]+x faster\)$$' $(BUILD)/out.txt
	# Total of (7i + 3j) mod 16 over a 4096 x 4096 matrix, computed independently.
	grep -qx 'ok: all three versions give the same column sums, total 125829120' $(BUILD)/out.txt
	$(BIN) 1 1 >/dev/null
	# Broken builds: a difference in the padded copy or in the row-order sums exits 1.
	$(call expect_fail,1,$(DIFFER),$(B)/conflict-broken 64 1)
	$(call expect_fail,1,$(DIFFER),$(B)/conflict-broken-row 64 1)
	# Bad arguments exit 2 with the usage line.
	$(call expect_usage,$(BIN) 0)
	$(call expect_usage,$(BIN) 16385)
	$(call expect_usage,$(BIN) -1)
	$(call expect_usage,$(BIN) 64x)
	$(call expect_usage,$(BIN) 64 0)
	$(call expect_usage,$(BIN) 64 101)
	$(call expect_usage,$(BIN) 64 1 1)
	# Each of the five allocations failing on its own exits 3 with the allocation message.
	for k in 1 2 3 4 5; do \
	  CONFLICT_FAIL_ALLOC=$$k $(B)/conflict-faults 64 1 >/dev/null 2>$(B)/fault.err; rc=$$?; \
	  test $$rc -eq 3 || { echo "allocation $$k failing: expected exit 3, got $$rc" >&2; exit 1; }; \
	  grep -qx 'allocation failed for N = 64' $(B)/fault.err || { cat $(B)/fault.err; exit 1; }; \
	done
	$(B)/conflict-faults 64 1 >/dev/null

clean:
	rm -rf $(BUILD)
