# Compensated sums with intrinsics and vector extensions; the CPU picks the version at run time.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
# No -march: one binary for all CPUs. The wide versions use the target attribute.
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
DEFS = -D_POSIX_C_SOURCE=200809L
SRC = main.c simd_sum.c
BUILD ?= build
B = $(abspath $(BUILD))

.PHONY: all test clean
all: $(BUILD)/simd_sum $(BUILD)/simd_sum-san

$(BUILD)/simd_sum: $(SRC) simd_sum.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) $(SRC) -o $@ -lm

$(BUILD)/simd_sum-san: $(SRC) simd_sum.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(DEFS) $(SRC) -o $@ -lm

test: all
	$(B)/simd_sum | tee $(B)/out.txt
	# The portable versions always run.
	grep -q '^vecext .*ms$$' $(B)/out.txt && grep -q '^scalar .*ms$$' $(B)/out.txt
	$(B)/simd_sum-san 1001 >/dev/null
	for a in 0 -1 5x 134217729 "5 5"; do rc=0; $(B)/simd_sum $$a 2>$(B)/err || rc=$$?; \
	  test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done
	# Fast math would delete the corrections, so it must not compile.
	! $(CC) $(CFLAGS) $(DEFS) -ffast-math -c simd_sum.c -o $(B)/rejected.o 2>$(B)/err
	grep -q 'compensated sums need strict floating point' $(B)/err

clean:
	rm -rf $(BUILD)
