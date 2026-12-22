# Compensated sums with intrinsics and vector extensions; the version is chosen at run time.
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
all: $(addprefix $(BUILD)/,simd_sum simd_sum-san simd_sum-broken)

$(BUILD)/simd_sum: $(SRC) simd_sum.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) $(SRC) -o $@ -lm

$(BUILD)/simd_sum-san: $(SRC) simd_sum.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(DEFS) $(SRC) -o $@ -lm

# Drops the correction at the end; "make test" requires that the checks notice.
$(BUILD)/simd_sum-broken: $(SRC) simd_sum.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEFS) -DNO_CORRECTION $(SRC) -o $@ -lm

# vector_adds FUNCTION REGISTER: packed double additions on that register in the function.
vector_adds = objdump -d --no-show-raw-insn $(B)/simd_sum | awk -v f="<$(1)>:" -v r="%$(2)" \
	'/^[0-9a-f]+ </ { on = ($$2 == f) } on && /addpd/ && index($$0, r) { c++ } END { print c + 0 }'

test: all
	$(B)/simd_sum | tee $(B)/out.txt
	# The portable versions always run.
	grep -q '^vecext .*ms$$' $(B)/out.txt && grep -q '^scalar .*ms$$' $(B)/out.txt
	# If the CPU has the instructions, those versions must have been tested too.
	for v in avx2 avx512; do f=$${v/avx512/avx512f}; \
	  if grep -qw $$f /proc/cpuinfo 2>/dev/null; then grep -q "^$$v .*ms$$" $(B)/out.txt; fi; done
ifeq ($(shell uname -m),x86_64)
	# This also covers the AVX-512 version on CPUs that cannot run it.
	test $$($(call vector_adds,sum_avx2,ymm)) -gt 0
	test $$($(call vector_adds,sum_avx512,zmm)) -gt 0
	test "$$(tail -n +3 $(B)/out.txt | cut -d' ' -f1 | tr '\n' ' ')" = "avx512 avx2 vecext scalar "
endif
	$(B)/simd_sum-san 1001 >/dev/null
	rc=0; $(B)/simd_sum-broken 1 >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1; grep -q 'cancellation' $(B)/err
	rc=0; $(B)/simd_sum-broken >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1; grep -q 'relative error' $(B)/err
	for a in 0 -1 5x 134217729 "5 5"; do rc=0; $(B)/simd_sum $$a 2>$(B)/err || rc=$$?; \
	  test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done
	# Fast math would delete the corrections or the infinity check, so it must not compile.
	for o in -ffast-math -ffinite-math-only; do \
	  if $(CC) $(CFLAGS) $(DEFS) $$o -c simd_sum.c -o $(B)/rejected.o 2>$(B)/err; then echo "$$o accepted" >&2; exit 1; fi; \
	  grep -q 'compensated sums need strict floating point' $(B)/err; done
	# gcc 12 and newer reject this one too. Other compilers must return the right result.
	if $(CC) $(CFLAGS) $(DEFS) -funsafe-math-optimizations $(SRC) -o $(B)/unsafe -lm 2>$(B)/err; \
	  then $(B)/unsafe 1001 >/dev/null; \
	  else grep -q 'compensated sums need strict floating point' $(B)/err; fi

clean:
	rm -rf $(BUILD)
