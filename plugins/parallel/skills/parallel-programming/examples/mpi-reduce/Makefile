SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
MPICC ?= mpicc
MPIEXEC ?= mpiexec
MPIEXEC_PREFLAGS ?=
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Werror -std=c17
BUILD ?= build

.PHONY: all test clean
all: $(BUILD)/sum_squares

$(BUILD)/sum_squares: sum_squares.c
	@mkdir -p $(BUILD)
	$(MPICC) $(CFLAGS) $< -o $@

# 3 ranks do not divide n = 100000, so the remainder path runs too.
test: $(BUILD)/sum_squares
	$(MPIEXEC) -n 1 $(MPIEXEC_PREFLAGS) ./$(BUILD)/sum_squares | grep -q 'sum 333338333350000$$'
	$(MPIEXEC) -n 3 $(MPIEXEC_PREFLAGS) ./$(BUILD)/sum_squares | grep -q 'sum 333338333350000$$'
	$(MPIEXEC) -n 4 $(MPIEXEC_PREFLAGS) ./$(BUILD)/sum_squares 2000000
	$(MPIEXEC) -n 3 $(MPIEXEC_PREFLAGS) ./$(BUILD)/sum_squares 2
	! $(MPIEXEC) -n 1 $(MPIEXEC_PREFLAGS) ./$(BUILD)/sum_squares 0 2>/dev/null
	! $(MPIEXEC) -n 1 $(MPIEXEC_PREFLAGS) ./$(BUILD)/sum_squares 12x 2>/dev/null

clean:
	rm -rf $(BUILD)
