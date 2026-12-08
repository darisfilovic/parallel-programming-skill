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
EXPECT = grep -q 'sum 333338333350000$$' <<<"$$out" || { echo "expected sum not found" >&2; exit 1; }
test: $(BUILD)/sum_squares
	out="$$($(call RUN,1))"; echo "$$out"; $(EXPECT)
	out="$$($(call RUN,3))"; echo "$$out"; $(EXPECT)
	$(call RUN,4) 2000000
	$(call RUN,3) 2
	rc=0; $(call RUN,1) 0 >/dev/null || rc=$$?; test $$rc -eq 2
	rc=0; $(call RUN,1) 12x >/dev/null || rc=$$?; test $$rc -eq 2

clean:
	rm -rf $(BUILD)
