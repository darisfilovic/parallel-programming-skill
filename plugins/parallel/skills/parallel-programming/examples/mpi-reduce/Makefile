SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
MPICC ?= mpicc
MPIEXEC ?= mpiexec
MPIEXEC_PREFLAGS ?=
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Werror -std=c17
BUILD ?= build
RUN = $(MPIEXEC) -n $(1) $(MPIEXEC_PREFLAGS) $(abspath $(BUILD))/sum_squares

.PHONY: all test clean
all: $(BUILD)/sum_squares

$(BUILD)/sum_squares: sum_squares.c
	@mkdir -p $(BUILD)
	$(MPICC) $(CFLAGS) $< -o $@

# 3 ranks do not divide n = 100000, so the remainder path runs too. The output is captured
# first (a failed launch stops the recipe), printed, then searched, so a wrong sum is shown.
# Bad input must give the program's usage exit code 2, not just any failure.
# $(1) = ranks, $(2) = n (empty for the default), $(3) = expected sum.
CHECK = out="$$($(call RUN,$(1)) $(2))"; echo "$$out"; \
	grep -q 'sum $(3)$$' <<<"$$out" || { echo "expected sum $(3) not found" >&2; exit 1; }
# $(1) = argument that must be rejected with the usage exit code 2.
REJECT = rc=0; $(call RUN,1) $(1) >/dev/null || rc=$$?; \
	test $$rc -eq 2 || { echo "argument '$(1)': expected exit 2, got $$rc" >&2; exit 1; }
test: $(BUILD)/sum_squares
	$(call CHECK,1,,333338333350000)
	$(call CHECK,3,,333338333350000)
	$(call CHECK,4,2000000,2666668666667000000)
	$(call CHECK,3,2,5)
	$(call CHECK,1,1,1)
	$(call REJECT,0)
	$(call REJECT,2000001)
	$(call REJECT,12x)

clean:
	rm -rf $(BUILD)
