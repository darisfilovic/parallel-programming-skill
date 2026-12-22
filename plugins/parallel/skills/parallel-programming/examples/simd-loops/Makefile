# Loops with a condition: which flags really vectorize them, checked in the machine code.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CLANG := $(shell $(CC) --version | grep -i clang)
X86 := $(filter x86_64,$(shell uname -m))
# AVX2 and FMA. -march=native would not run on older CPUs than the build machine; the program
# checks the CPU at start.
ISA ?= $(if $(X86),-march=x86-64-v3)
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
# gcc needs both. They do not assume the absence of NaN, unlike -ffast-math.
FPFLAGS = -fno-math-errno -fno-trapping-math
NOVEC = -DSCALAR $(if $(CLANG),-fno-vectorize -fno-slp-vectorize,-fno-tree-vectorize)
# clang warns that it cannot vectorize timestep_reduction; that is the point of the example.
VEC = -fopenmp-simd $(if $(CLANG),-Wno-pass-failed)
REPORT = $(if $(CLANG),-Rpass=loop-vectorize -Rpass-missed=loop-vectorize,-fopt-info-vec-optimized)
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
DEFS = -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))

.PHONY: all test report clean
all: $(BUILD)/simd_loops $(BUILD)/simd_loops-san

# In the scalar build the pragmas have no effect, because -fopenmp-simd is missing.
$(BUILD)/%: %.c kernels.c kernels.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(ISA) $(FPFLAGS) $(NOVEC) -Wno-unknown-pragmas -c kernels.c -o $@-scalar.o
	$(CC) $(CFLAGS) $(ISA) $(FPFLAGS) $(VEC) -c kernels.c -o $@-vector.o
	$(CC) $(CFLAGS) $(ISA) $(DEFS) $< $@-scalar.o $@-vector.o -o $@ -lm

$(BUILD)/%-san: %.c kernels.c kernels.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(ISA) $(FPFLAGS) $(NOVEC) -Wno-unknown-pragmas -c kernels.c -o $@-scalar.o
	$(CC) $(CFLAGS) $(SAN) $(ISA) $(FPFLAGS) $(VEC) -c kernels.c -o $@-vector.o
	$(CC) $(CFLAGS) $(SAN) $(ISA) $(DEFS) $< $@-scalar.o $@-vector.o -o $@ -lm

# packed FILE FUNCTION: how many 256-bit sqrt, div and add instructions on doubles the function
# has. Scalar code uses sqrtsd, divsd and addsd; xmm registers appear in scalar code too.
packed = objdump -d --no-show-raw-insn $(1) | awk -v f="<$(2)>:" \
	'/^[0-9a-f]+ </ { on = ($$2 == f); seen += on } \
	 on && /v(sqrt|div|add|fmadd[0-9]*)pd.*%ymm/ { c++ } \
	 END { if (!seen) { print "no function " f > "/dev/stderr"; exit 2 }; print c + 0 }'

test: all
	$(B)/simd_loops
	for n in 0 1 3 4 5 255 256 257 1000; do $(B)/simd_loops-san $$n >/dev/null || exit 1; done
	for a in -1 5x 100000001 "5 5"; do rc=0; $(B)/simd_loops $$a 2>$(B)/err || rc=$$?; \
	  test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done
ifneq ($(X86),)
	# The proof is in the machine code, not in the compiler's report.
	for f in timestep_blocked $(if $(CLANG),,timestep_reduction) mass_sum; do \
	  v=$$($(call packed,$(B)/simd_loops-vector.o,$${f}_vector)); \
	  s=$$($(call packed,$(B)/simd_loops-scalar.o,$${f}_scalar)); \
	  echo "$$f: packed instructions: vector build $$v, scalar build $$s"; \
	  test $$v -gt 0 && test $$s -eq 0 || { echo "FAIL: $$f" >&2; exit 1; }; done
endif

# What the compiler says about the loops with and without the two flags, next to the number of
# packed instructions it really generated. gcc reports success in both cases.
report:
	@mkdir -p $(BUILD)
	@for fp in "" "$(FPFLAGS)"; do echo "flags: $${fp:-none}"; \
	  $(CC) $(CFLAGS) $(ISA) $$fp $(VEC) $(REPORT) -c kernels.c -o $(B)/report.o 2>&1 | grep -E 'vectorized' | sort -u; \
	  for f in timestep_reduction timestep_blocked; do \
	    echo "  $$f: $$($(call packed,$(B)/report.o,$${f}_vector)) packed instructions"; done; done

clean:
	rm -rf $(BUILD)
