# Shared by the chapter 8 MPI examples: compilers, launcher and test helpers.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
MPICC ?= mpicc
MPIEXEC ?= mpiexec
MPIEXEC_PREFLAGS ?=
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
BUILD ?= build
B = $(abspath $(BUILD))
# $(1) = ranks. A deadlock must fail the test, not hang it.
RUN = timeout -k 10 60 $(MPIEXEC) -n $(1) $(MPIEXEC_PREFLAGS)

comma := ,

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
# Launchers mix their own lines into stderr, so the pattern may match anywhere.
expect_fail = rc=0; $(3) >/dev/null 2>$(B)/$@.err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/$@.err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/$@.err || { cat $(B)/$@.err; echo "missing $(2): $(3)" >&2; exit 1; }
# expect_line LINE CMD: CMD succeeds and prints exactly LINE.
expect_line = out="$$($(2))" || { echo "$$out"; echo "failed: $(2)" >&2; exit 1; }; echo "$$out"; \
	grep -qxF $(1) <<<"$$out" || { echo "missing $(1): $(2)" >&2; exit 1; }

# Starting a launcher takes seconds, so the three groups of every example run at the same time.
.DEFAULT_GOAL := all
.PHONY: all test test-ok test-broken test-args clean
test: all
	$(MAKE) --no-print-directory -j3 test-ok test-broken test-args
test-ok test-broken test-args: all
clean:
	rm -rf $(BUILD)
