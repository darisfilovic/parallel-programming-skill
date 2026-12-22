# Loop dependences and omp simd: correct forms, and a false promise that must give wrong numbers.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CLANG := $(shell $(CC) --version | grep -i clang)
# AVX2, so that vectors are long enough to collide. -march=native would tie the binary to this CPU.
ISA ?= $(if $(filter x86_64,$(shell uname -m)),-march=x86-64-v3)
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# clang does not vectorize at -O1 and would warn about every pragma.
SAN += $(if $(CLANG),-Wno-pass-failed)
# The comparison is exact, so keep fused multiply-add from rounding one version differently.
SIMD = -fopenmp-simd -ffp-contract=off
BUILD ?= build
B = $(abspath $(BUILD))

.PHONY: all test clean
all: $(addprefix $(BUILD)/,dependence dependence-san dependence-broken $(if $(CLANG),dependence-o2))

$(BUILD)/dependence: dependence.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(ISA) $(SIMD) $< -o $@

$(BUILD)/dependence-san: dependence.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(ISA) $(SIMD) $< -o $@

$(BUILD)/dependence-broken: dependence.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(ISA) $(SIMD) -DFALSE_PROMISE $< -o $@

# clang vectorizes the lane histogram only without unrolling; that run finds shared lanes.
$(BUILD)/dependence-o2: dependence.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -O2 -fno-unroll-loops -Wno-pass-failed $(ISA) $(SIMD) $< -o $@

test: all
	$(B)/dependence
	$(if $(CLANG),$(B)/dependence-o2 >/dev/null)
	rc=0; $(B)/dependence x 2>$(B)/err || rc=$$?; test $$rc -eq 2; grep -q '^usage: ' $(B)/err
	$(B)/dependence-san >/dev/null
	# The wrong pragma compiles without a warning (-Werror) and gives wrong numbers.
	rc=0; $(B)/dependence-broken >/dev/null 2>$(B)/err || rc=$$?; cat $(B)/err; \
	  test $$rc -eq 1 && grep -q '^FAIL: recurrence with a run-time lag: ' $(B)/err || { echo "expected a wrong recurrence, got exit $$rc" >&2; exit 1; }

clean:
	rm -rf $(BUILD)
