# Memory checks: Valgrind needs -g -O0 (at -O1 and above GCC can delete or fold the faulty
# code and Valgrind then reports nothing). AddressSanitizer is a separate build, because the
# two tools cannot run on the same binary.
# pipefail, so a checker failing in front of grep fails the recipe. No -e: the negative
# tests read the checker's exit code themselves.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
WARN = -Wall -Wextra -Wpedantic -std=c17
VG_CFLAGS = -g -O0 $(WARN)
ASAN_CFLAGS = -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined $(WARN)
VALGRIND = valgrind --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite \
           --track-origins=yes --quiet
BUILD ?= build

.PHONY: all test valgrind asan clean
all: $(BUILD)/fixed-vg $(BUILD)/buggy-vg $(BUILD)/fixed-asan $(BUILD)/buggy-asan

$(BUILD)/%-vg: %.c
	@mkdir -p $(BUILD)
	$(CC) $(VG_CFLAGS) $< -o $@

$(BUILD)/%-asan: %.c
	@mkdir -p $(BUILD)
	$(CC) $(ASAN_CFLAGS) $< -o $@

# Run both a found (3) and a not-found (42) value, and check the printed position.
valgrind: $(BUILD)/fixed-vg
	$(VALGRIND) $(abspath $(BUILD))/fixed-vg 3 | grep -x 'position 3'
	$(VALGRIND) $(abspath $(BUILD))/fixed-vg 42 | grep -x 'position -1'

asan: $(BUILD)/fixed-asan
	ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 $(abspath $(BUILD))/fixed-asan 3 \
		| grep -x 'position 3'
	ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 $(abspath $(BUILD))/fixed-asan 42 \
		| grep -x 'position -1'

# The buggy program must fail both checks with the checker's own exit code, not just crash.
test: valgrind asan $(BUILD)/buggy-vg $(BUILD)/buggy-asan
	$(VALGRIND) $(abspath $(BUILD))/buggy-vg 3 >$(BUILD)/buggy-vg.log 2>&1; rc=$$?; \
	test $$rc -eq 99 || { cat $(BUILD)/buggy-vg.log; echo "expected Valgrind exit 99, got $$rc" >&2; exit 1; }
	ASAN_OPTIONS=exitcode=98 $(abspath $(BUILD))/buggy-asan 3 >$(BUILD)/buggy-asan.log 2>&1; rc=$$?; \
	test $$rc -eq 98 || { cat $(BUILD)/buggy-asan.log; echo "expected ASan exit 98, got $$rc" >&2; exit 1; }

clean:
	rm -rf $(BUILD)
