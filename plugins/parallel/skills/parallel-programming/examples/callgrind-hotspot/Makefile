# Find the hot spot with Callgrind and check that the profile names it.
# Profile an optimized build with debug info (-O2 -g): a -O0 profile shows where unoptimized
# code spends time, which is often not where the real build does.
# Callgrind runs the program on a simulated CPU (tens of times slower) and runs threads one at
# a time, so profile a small but representative input; use a sampling profiler such as
# `perf record -g` for full-size or threaded runs.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
BIN = $(abspath $(BUILD))/hotspot
OUT = $(abspath $(BUILD))/callgrind.out

.PHONY: all test profile clean
all: $(BUILD)/hotspot

$(BUILD)/hotspot: hotspot.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< -o $@

expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

# The hottest function by instructions (Ir) must be smooth. callgrind_annotate sorts the
# function list by cost, so the first line naming a function of hotspot.c is the hot spot.
profile: $(BUILD)/hotspot
	command -v valgrind >/dev/null || { echo "valgrind not found" >&2; exit 1; }
	command -v callgrind_annotate >/dev/null || { echo "callgrind_annotate not found" >&2; exit 1; }
	rm -f $(OUT)
	valgrind --tool=callgrind --callgrind-out-file=$(OUT) $(BIN) 200 >$(BUILD)/profile.stdout 2>$(BUILD)/callgrind.log
	grep -x 'sum 1.000000000000' $(BUILD)/profile.stdout
	callgrind_annotate $(OUT) >$(BUILD)/annotate.txt
	grep -m1 -E 'hotspot\.c:[A-Za-z_]+' $(BUILD)/annotate.txt >$(BUILD)/top.txt
	grep -q 'hotspot\.c:smooth' $(BUILD)/top.txt || { cat $(BUILD)/annotate.txt; echo "smooth is not the top function" >&2; exit 1; }
	cat $(BUILD)/top.txt

test: $(BUILD)/hotspot profile
	$(BIN) 1000 | grep -x 'sum 1.000000000000'
	$(call expect_exit,2,$(BIN))
	$(call expect_exit,2,$(BIN) 0)
	$(call expect_exit,2,$(BIN) 100001)
	$(call expect_exit,2,$(BIN) 10x)
	$(call expect_exit,2,$(BIN) 1 2)

clean:
	rm -rf $(BUILD)
