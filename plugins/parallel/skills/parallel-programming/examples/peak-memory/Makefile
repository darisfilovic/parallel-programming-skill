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
VARIANTS = $(BUILD)/peak_rss-early $(BUILD)/peak_rss-notouch $(BUILD)/peak_rss-nofree
all: $(BUILD)/peak_rss $(VARIANTS)

# _DEFAULT_SOURCE for getrusage under -std=c17.
$(BUILD)/peak_rss: peak_rss.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $< -o $@

# Deliberately broken builds; the program's own checks must catch each one (exit 1):
# early: writes the block right after malloc; notouch: never writes it; nofree: keeps it.
$(BUILD)/peak_rss-early: peak_rss.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -DPEAK_RSS_TOUCH_EARLY $< -o $@

$(BUILD)/peak_rss-notouch: peak_rss.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -DPEAK_RSS_NO_TOUCH $< -o $@

$(BUILD)/peak_rss-nofree: peak_rss.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -DPEAK_RSS_NO_FREE $< -o $@

expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

# expect_fail_msg BINARY MESSAGE: exit 1 and MESSAGE on stderr (stderr goes to a file, since
# "| grep -q" could stop reading early and kill the writer).
expect_fail_msg = $(abspath $(1)) 64 >/dev/null 2>$(abspath $(1)).err; rc=$$?; \
	test $$rc -eq 1 || { echo "expected exit 1, got $$rc: $(1)" >&2; exit 1; }; \
	grep -q $(2) $(abspath $(1)).err || { cat $(abspath $(1)).err; echo "missing message: $(2)" >&2; exit 1; }

test: $(BUILD)/peak_rss $(VARIANTS)
	$(BIN) | grep -E '^peak RSS growth after malloc [0-9.]+ MiB, after first touch [0-9.]+ MiB$$'
	$(BIN) 64 | grep -E '^VmRSS in use [0-9.]+ MiB, after free [0-9.]+ MiB, VmHWM [0-9.]+ MiB$$'
	# Each broken build is reported as a failed expectation.
	$(call expect_fail_msg,$(BUILD)/peak_rss-early,'malloc alone made the memory resident')
	$(call expect_fail_msg,$(BUILD)/peak_rss-notouch,'did not raise the peak RSS')
	$(call expect_fail_msg,$(BUILD)/peak_rss-nofree,'RSS not released by free')
	# The bounds: 16 MiB is accepted, 15 and 1048577 are not.
	$(BIN) 16 >/dev/null
	$(call expect_exit,2,$(BIN) 15)
	$(call expect_exit,2,$(BIN) 1048577)
	# Output that cannot be written exits 3.
	$(BIN) 64 >/dev/full 2>/dev/null; rc=$$?; test $$rc -eq 3 || { echo "expected exit 3 on /dev/full, got $$rc" >&2; exit 1; }
	# Bad arguments exit 2.
	$(call expect_exit,2,$(BIN) abc)
	$(call expect_exit,2,$(BIN) 8)
	$(call expect_exit,2,$(BIN) 64x)
	$(call expect_exit,2,$(BIN) -64)
	$(call expect_exit,2,$(BIN) 64 1)
	$(call expect_exit,2,$(BIN) 99999999999999999999)

clean:
	rm -rf $(BUILD)
