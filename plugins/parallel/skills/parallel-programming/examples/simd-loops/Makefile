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
all: $(addprefix $(BUILD)/,simd_loops simd_loops-san simd_loops-broken)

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

# A mask that lets every cell through; "make test" requires that the checks notice.
$(BUILD)/simd_loops-broken: simd_loops.c kernels.c kernels.h $(BUILD)/simd_loops
	$(CC) $(CFLAGS) $(ISA) $(FPFLAGS) $(VEC) '-DREAL_CELL=type[i]' -c kernels.c -o $@-vector.o
	$(CC) $(CFLAGS) $(ISA) $(DEFS) $< $(BUILD)/simd_loops-scalar.o $@-vector.o -o $@ -lm

# packed FILE FUNCTION OPERATION: packed double instructions of that kind in the function, for any
# vector width. Scalar code has sqrtsd, divsd and addsd instead. x86 only.
packed = objdump -d --no-show-raw-insn $(1) | awk -v f="<$(2)>:" -v op="[ \t]v?($(3))pd" \
	'/^[0-9a-f]+ </ { on = ($$2 == f); seen += on } \
	 on && $$0 ~ op { c++ } \
	 END { if (!seen) { print "no function " f > "/dev/stderr"; exit 2 }; print c + 0 }'
# expect_packed FUNCTION OPERATION: in the vector build, and not in the scalar one.
expect_packed = v=$$($(call packed,$(B)/simd_loops-vector.o,$(1)_vector,$(2))); \
	s=$$($(call packed,$(B)/simd_loops-scalar.o,$(1)_scalar,$(2))); \
	echo "$(1): packed $(2): vector build $$v, scalar build $$s"; \
	test $$v -gt 0 && test $$s -eq 0 || { echo "FAIL: $(1)" >&2; exit 1; }

test: all
	$(B)/simd_loops
	for n in 0 1 3 4 5 255 256 257 1000; do $(B)/simd_loops-san $$n >/dev/null || exit 1; done
	for a in -1 5x 100000001 "5 5"; do rc=0; $(B)/simd_loops $$a 2>$(B)/err || rc=$$?; \
	  test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done
	rc=0; $(B)/simd_loops-broken >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1; \
	  for k in 'timestep reduction' 'timestep blocked' 'mass sum'; do grep -q "^FAIL: $$k " $(B)/err; done
ifneq ($(X86),)
	# The proof is in the machine code, not in the compiler's report.
	$(call expect_packed,timestep_blocked,sqrt)
	$(call expect_packed,timestep_blocked,div)
# gcc keeps the two conditional reductions scalar with plain SSE2.
ifeq ($(filter -march=x86-64,$(ISA)),)
	$(call expect_packed,mass_sum,add|fmadd[0-9]+)
ifeq ($(CLANG),)
	$(call expect_packed,timestep_reduction,sqrt)
	$(call expect_packed,timestep_reduction,div)
endif
endif
	$(MAKE) --no-print-directory report BUILD=$(BUILD) CC=$(CC) >$(B)/report.txt
	grep -q vectorized $(B)/report.txt
else
	@echo "SKIPPED: the machine-code check knows only x86 instructions"
endif

# What the compiler says about the loops with and without the two flags, next to the number of
# packed square roots it really generated. gcc reports success in both cases. x86 only.
report:
	@mkdir -p $(BUILD)
	@for fp in "" "$(FPFLAGS)"; do echo "flags: $${fp:-none}"; \
	  $(CC) $(CFLAGS) $(ISA) $$fp $(VEC) $(REPORT) -c kernels.c -o $(B)/report.o 2>$(B)/report.err || \
	    { cat $(B)/report.err >&2; exit 1; }; \
	  grep vectorized $(B)/report.err | sort -u; \
	  for f in timestep_reduction timestep_blocked; do \
	    echo "  $$f: $$($(call packed,$(B)/report.o,$${f}_vector,sqrt)) packed sqrt"; done; done

clean:
	rm -rf $(BUILD)
