# Function-level OpenMP: private and shared work arrays in a routine called by a whole team.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# The comparison is exact, so keep fused multiply-add from rounding one version differently.
# _POSIX_C_SOURCE is for nanosleep under -std=c17.
OPTS = -fopenmp -ffp-contract=off -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))
# A lost barrier can hang; the timeout turns that into a failure.
RUN = timeout 60 env

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(RUN) $(3) >/dev/null 2>$(B)/err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/err || { cat $(B)/err; echo "missing $(2): $(3)" >&2; exit 1; }

.PHONY: all test tsan clean
all: $(addprefix $(B)/,split split-san split-broken)

$(B)/split: split.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) $< -o $@

# Sanitizers plus the test hooks: a slow thread and failing allocations.
$(B)/split-san: split.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(SAN) $(OPTS) -DSPLIT_TESTING $< -o $@

$(B)/split-broken: split.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) -DSPLIT_TESTING -DSPLIT_BREAK $< -o $@

test: all
	$(RUN) OMP_NUM_THREADS=4 $(B)/split
	for p in 1 2 3; do $(RUN) OMP_NUM_THREADS=$$p $(B)/split 101 67 21 >/dev/null; done
	# More threads than rows, and a slow first thread.
	for a in "3 3 1" "3 9 1" "3 9 2" "5 3 7" "40 33 5"; do $(RUN) OMP_NUM_THREADS=7 $(B)/split-san $$a >/dev/null; done
	# The serial step makes 2 allocations, the team of 4 makes calls 3 to 7. Whichever fails, all
	# threads must leave together: no hang, no leak, exit 3. Calls 8 to 13 belong to the two teams.
	for k in 1 2 3 4 5 6 7; do \
	  $(call expect_fail,3,'^allocation failed for 9 x 9$$',SPLIT_FAIL_ALLOC=$$k OMP_NUM_THREADS=4 $(B)/split-san 9 9 1); done
	$(RUN) SPLIT_FAIL_ALLOC=14 OMP_NUM_THREADS=4 $(B)/split-san 9 9 1 >/dev/null
	for p in 2 4; do \
	  $(call expect_fail,1,'^FAIL: the threaded result differs from the serial result$$',OMP_NUM_THREADS=$$p $(B)/split-broken 40 40 5); done
	(ulimit -v 5000000; $(call expect_fail,3,'^allocation failed for 20000 x 20000$$',OMP_NUM_THREADS=2 $(B)/split 20000 20000 1))
	for a in "2 9 1" "9 9" "9 9 0" "9 9x 1" "-9 9 1"; do $(call expect_fail,2,'^usage: ',$(B)/split $$a); done

# Race check with clang and Archer. ../Makefile runs it where they are installed.
include ../archer.mk
tsan:
	@mkdir -p $(B)
	clang $(TSAN) $(OPTS) split.c -o $(B)/split-tsan
	clang $(TSAN) $(OPTS) -DSPLIT_BREAK split.c -o $(B)/split-tsan-broken
	$(call race_free,$(B)/split-tsan 40 40 5)
	$(call has_race,$(B)/split-tsan-broken 40 40 5)

clean:
	rm -rf $(BUILD)
