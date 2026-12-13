# Cache conflict misses: column sums with a power-of-two leading dimension, padded, and with the
# loops interchanged. The test checks that the three versions agree, the output format, the
# bad-argument exits and a deliberately broken build. Timings are printed, not asserted.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
BIN = $(abspath $(BUILD))/conflict

.PHONY: all test clean
all: $(BUILD)/conflict $(BUILD)/conflict-broken

# _POSIX_C_SOURCE for clock_gettime under -std=c17.
$(BUILD)/conflict: conflict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L $< -o $@ -lm

$(BUILD)/conflict-broken: conflict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L -DCONFLICT_BREAK $< -o $@ -lm

expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

test: all
	$(BIN) 4096 2 > $(BUILD)/out.txt
	cat $(BUILD)/out.txt
	grep -qx 'n 4096, stride 32768 bytes, min of 2 runs' $(BUILD)/out.txt
	grep -qE '^column order, ld 4096: [0-9.]+ ms$$' $(BUILD)/out.txt
	grep -qE '^column order, ld 4104: [0-9.]+ ms \([0-9.]+x faster\)$$' $(BUILD)/out.txt
	grep -qE '^row order,    ld 4096: [0-9.]+ ms \([0-9.]+x faster\)$$' $(BUILD)/out.txt
	grep -qx 'ok: all three versions give the same column sums' $(BUILD)/out.txt
	$(call expect_exit,0,$(BIN) 1 1)
	$(abspath $(BUILD))/conflict-broken 64 1 >/dev/null 2>$(BUILD)/broken.err; rc=$$?; \
	test $$rc -eq 1 || { echo "broken build: expected exit 1, got $$rc" >&2; exit 1; }
	grep -qx 'FAIL: column sums differ between the three versions' $(BUILD)/broken.err
	# Bad arguments exit 2.
	$(call expect_exit,2,$(BIN) 0)
	$(call expect_exit,2,$(BIN) 16385)
	$(call expect_exit,2,$(BIN) -1)
	$(call expect_exit,2,$(BIN) 64x)
	$(call expect_exit,2,$(BIN) 64 0)
	$(call expect_exit,2,$(BIN) 64 101)
	$(call expect_exit,2,$(BIN) 64 1 1)

clean:
	rm -rf $(BUILD)
