# Peak memory: the program checks its own expectations (lazy allocation, first touch, VmHWM)
# and exits 1 if any fails. The test runs it as is and as a deliberately broken build.
# The VmRSS line is Linux only; the test targets Linux.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
BIN = $(abspath $(BUILD))/peak_rss

.PHONY: all test clean
all: $(BUILD)/peak_rss $(BUILD)/peak_rss-early

# _DEFAULT_SOURCE for getrusage under -std=c17.
$(BUILD)/peak_rss: peak_rss.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $< -o $@

# Same program, but it writes the block right after malloc: its own check must fail.
$(BUILD)/peak_rss-early: peak_rss.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -DPEAK_RSS_TOUCH_EARLY $< -o $@

expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

test: $(BUILD)/peak_rss $(BUILD)/peak_rss-early
	$(BIN) | grep -E '^peak RSS growth after malloc [0-9.]+ MiB, after first touch [0-9.]+ MiB$$'
	$(BIN) 64 | grep -E '^VmRSS in use [0-9.]+ MiB, after free [0-9.]+ MiB, VmHWM [0-9.]+ MiB$$'
	# Pages written at malloc time must be reported as a failed expectation (exit 1).
	# (stderr goes to a file: "| grep -q" could stop reading early and kill the writer.)
	$(abspath $(BUILD))/peak_rss-early 64 >/dev/null 2>$(BUILD)/early.err; rc=$$?; \
	test $$rc -eq 1 || { echo "expected exit 1, got $$rc" >&2; exit 1; }
	grep -q 'malloc alone made the memory resident' $(BUILD)/early.err
	# Bad arguments exit 2.
	$(call expect_exit,2,$(BIN) abc)
	$(call expect_exit,2,$(BIN) 8)
	$(call expect_exit,2,$(BIN) 64x)
	$(call expect_exit,2,$(BIN) -64)
	$(call expect_exit,2,$(BIN) 64 1)
	$(call expect_exit,2,$(BIN) 99999999999999999999)

clean:
	rm -rf $(BUILD)
