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
VALGRIND ?= valgrind
CALLGRIND_ANNOTATE ?= callgrind_annotate

.PHONY: all test profile clean
all: $(BUILD)/hotspot

$(BUILD)/hotspot: hotspot.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< -o $@

expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

# The hottest function by instructions (Ir) must be smooth, with most of the program's
# instructions. callgrind_annotate sorts functions by cost, so the first line naming a
# function of hotspot.c is the hot spot; its share is computed from the Ir counts against
# the PROGRAM TOTALS line, which every callgrind_annotate version prints.
profile: $(BUILD)/hotspot
	command -v $(VALGRIND) >/dev/null || { echo "valgrind not found: $(VALGRIND)" >&2; exit 1; }
	command -v $(CALLGRIND_ANNOTATE) >/dev/null || { echo "callgrind_annotate not found" >&2; exit 1; }
	rm -f $(OUT)
	$(VALGRIND) --tool=callgrind --callgrind-out-file=$(OUT) $(BIN) 200 >$(BUILD)/profile.stdout 2>$(BUILD)/callgrind.log
	grep -x 'sum 1.000000000000' $(BUILD)/profile.stdout
	$(CALLGRIND_ANNOTATE) $(OUT) >$(BUILD)/annotate.txt
	grep -m1 -E 'hotspot\.c:[A-Za-z_]+' $(BUILD)/annotate.txt >$(BUILD)/top.txt
	grep -q 'hotspot\.c:smooth' $(BUILD)/top.txt || { cat $(BUILD)/annotate.txt; echo "smooth is not the top function" >&2; exit 1; }
	awk 'FNR == 1 { file++ } \
	  file == 1 && /PROGRAM TOTALS/ { gsub(",", "", $$1); total = $$1 } \
	  file == 2 { gsub(",", "", $$1); top = $$1 } \
	  END { if (total <= 0 || top <= 0 || top / total < 0.5) exit 1 }' $(BUILD)/annotate.txt $(BUILD)/top.txt \
	  || { cat $(BUILD)/annotate.txt; echo "smooth has less than half of all instructions" >&2; exit 1; }
	cat $(BUILD)/top.txt

test: $(BUILD)/hotspot profile
	$(BIN) 1000 | grep -x 'sum 1.000000000000'
	# The centre value pins down the weights 0.25, 0.5, 0.25.
	$(BIN) 1 | grep -x 'centre 0.500000000000'
	$(BIN) 2 | grep -x 'centre 0.375000000000'
	# The profile target fails when a tool is missing.
	$(MAKE) --no-print-directory profile BUILD=$(BUILD) VALGRIND=no-such-valgrind >/dev/null 2>$(BUILD)/novg.err; rc=$$?; \
	test $$rc -ne 0 || { echo "profile passed without valgrind" >&2; exit 1; }
	grep -q 'valgrind not found' $(BUILD)/novg.err
	$(MAKE) --no-print-directory profile BUILD=$(BUILD) CALLGRIND_ANNOTATE=no-such-annotate >/dev/null 2>$(BUILD)/noann.err; rc=$$?; \
	test $$rc -ne 0 || { echo "profile passed without callgrind_annotate" >&2; exit 1; }
	grep -q 'callgrind_annotate not found' $(BUILD)/noann.err
	# Output that cannot be written exits 3.
	$(BIN) 1 >/dev/full 2>/dev/null; rc=$$?; test $$rc -eq 3 || { echo "expected exit 3 on /dev/full, got $$rc" >&2; exit 1; }
	$(call expect_exit,2,$(BIN))
	$(call expect_exit,2,$(BIN) 0)
	$(call expect_exit,2,$(BIN) 100001)
	$(call expect_exit,2,$(BIN) 10x)
	$(call expect_exit,2,$(BIN) 1 2)

clean:
	rm -rf $(BUILD)
