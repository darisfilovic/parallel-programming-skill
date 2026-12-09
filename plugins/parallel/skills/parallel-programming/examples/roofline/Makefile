# Roofline calculator. The tests compare whole outputs against hand-computed values and check
# that every kind of bad input exits 2.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
BIN = $(abspath $(BUILD))/roofline

.PHONY: all test clean
all: $(BUILD)/roofline

$(BUILD)/roofline: roofline.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< -o $@ -lm

# expect_out "EXPECTED" CMD...: CMD must exit 0 and print exactly EXPECTED (\n separates
# lines). The exit status is checked separately: a process substitution would lose it.
expect_out = out=$$($(2)); rc=$$?; test $$rc -eq 0 || { echo "exit $$rc: $(2)" >&2; exit 1; }; \
	diff <(printf '%b\n' $(1)) <(printf '%s\n' "$$out") || { echo "wrong output: $(2)" >&2; exit 1; }
expect_exit = $(2) >/dev/null 2>&1; rc=$$?; test $$rc -eq $(1) || { echo "expected exit $(1), got $$rc: $(2)" >&2; exit 1; }

test: $(BUILD)/roofline
	# 16 physical cores x 3.0 GHz x 4 doubles (256-bit) x 2 FMA units x 2 = 768 GFLOP/s.
	$(call expect_out,'peak 768.000 GFLOP/s',$(BIN) peak 16 3.0 4 2)
	# DDR5-5600, 4 channels: 5600e6 x 8 B x 4 = 179.2 GB/s; two sockets double it.
	$(call expect_out,'bandwidth 179.200 GB/s',$(BIN) bw 5600 4)
	$(call expect_out,'bandwidth 358.400 GB/s',$(BIN) bw 5600 4 2)
	# Triad, 2 flops per 24 bytes, on 768 GFLOP/s and a measured 150 GB/s: memory bound.
	$(call expect_out,'intensity 0.0833 FLOP/byte\nbalance 5.1200 FLOP/byte\nattainable 12.500 GFLOP/s (1.63% of peak)\nmemory-bound',$(BIN) point 768 150 2 24)
	# Dense kernel, 64 flops per 4 bytes: compute bound, capped at the peak.
	$(call expect_out,'intensity 16.0000 FLOP/byte\nbalance 5.1200 FLOP/byte\nattainable 768.000 GFLOP/s (100.00% of peak)\ncompute-bound',$(BIN) point 768 150 64 4)
	# Exactly at the ridge point (100 / 50 = 2 = 4 / 2).
	$(call expect_out,'intensity 2.0000 FLOP/byte\nbalance 2.0000 FLOP/byte\nattainable 100.000 GFLOP/s (100.00% of peak)\nridge',$(BIN) point 100 50 4 2)
	# A copy kernel has no flops: intensity 0 is valid input.
	$(call expect_out,'intensity 0.0000 FLOP/byte\nbalance 5.1200 FLOP/byte\nattainable 0.000 GFLOP/s (0.00% of peak)\nmemory-bound',$(BIN) point 768 150 0 16)
	# Bad input exits 2: missing, extra, unknown, non-numeric, zero, negative, inf, nan, trailing.
	$(call expect_exit,2,$(BIN))
	$(call expect_exit,2,$(BIN) peak 16 3.0 4)
	$(call expect_exit,2,$(BIN) peak 16 3.0 4 2 1)
	$(call expect_exit,2,$(BIN) roof 1 2 3 4)
	$(call expect_exit,2,$(BIN) peak 16 abc 4 2)
	$(call expect_exit,2,$(BIN) peak 0 3.0 4 2)
	$(call expect_exit,2,$(BIN) bw 5600 -4)
	$(call expect_exit,2,$(BIN) bw 5600 4 0)
	$(call expect_exit,2,$(BIN) point 768 0 2 24)
	$(call expect_exit,2,$(BIN) point 768 150 2 0)
	$(call expect_exit,2,$(BIN) point 768 150 -1 24)
	$(call expect_exit,2,$(BIN) point inf 150 2 24)
	$(call expect_exit,2,$(BIN) point 768 nan 2 24)
	$(call expect_exit,2,$(BIN) point 768 1e999 2 24)
	$(call expect_exit,2,$(BIN) point 768 150 2 24x)
	# Zero is rejected for every argument except FLOPS; extra arguments for bw are rejected.
	$(call expect_exit,2,$(BIN) peak 16 0 4 2)
	$(call expect_exit,2,$(BIN) peak 16 3.0 0 2)
	$(call expect_exit,2,$(BIN) peak 16 3.0 4 0)
	$(call expect_exit,2,$(BIN) bw 0 4)
	$(call expect_exit,2,$(BIN) bw 5600 0)
	$(call expect_exit,2,$(BIN) bw 5600 4 2 1)
	$(call expect_exit,2,$(BIN) point 0 150 2 24)
	# Out-of-range input (ERANGE) and results that overflow exit 2, never "inf".
	$(call expect_exit,2,$(BIN) point 768 150 1e-310 24)
	$(call expect_exit,2,$(BIN) peak 1e300 1e300 4 2)
	$(call expect_exit,2,$(BIN) bw 1e300 1e300)
	$(call expect_exit,2,$(BIN) point 1e300 1e-300 1 1)
	# "-0" FLOPS prints plain zeros, not "-0.0000".
	$(call expect_out,'intensity 0.0000 FLOP/byte\nbalance 5.1200 FLOP/byte\nattainable 0.000 GFLOP/s (0.00% of peak)\nmemory-bound',$(BIN) point 768 150 -0 16)
	# Output that cannot be written exits 3.
	$(BIN) peak 16 3.0 4 2 >/dev/full 2>/dev/null; rc=$$?; test $$rc -eq 3 || { echo "expected exit 3 on /dev/full, got $$rc" >&2; exit 1; }

clean:
	rm -rf $(BUILD)
