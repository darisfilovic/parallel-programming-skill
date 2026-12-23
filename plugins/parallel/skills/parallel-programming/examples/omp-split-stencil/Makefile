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
	OMP_NUM_THREADS=4 $(B)/split
	for p in 1 2 3; do OMP_NUM_THREADS=$$p $(B)/split 101 67 21 >/dev/null; done
	# More threads than rows, and a slow first thread.
	for a in "3 3 1" "3 9 2" "5 3 7" "40 33 5"; do OMP_NUM_THREADS=7 $(B)/split-san $$a >/dev/null; done
	# The serial step makes 2 allocations, the team of 4 makes calls 3 to 7. Whichever fails, all
	# threads must leave together: no hang, no leak, exit 3.
	for k in 1 2 3 4 5 6 7; do rc=0; \
	  SPLIT_FAIL_ALLOC=$$k OMP_NUM_THREADS=4 timeout 60 $(B)/split-san 9 9 1 >/dev/null 2>$(B)/err || rc=$$?; \
	  test $$rc -eq 3; grep -qx 'allocation failed for 9 x 9' $(B)/err; done
	SPLIT_FAIL_ALLOC=8 OMP_NUM_THREADS=4 $(B)/split-san 9 9 1 >/dev/null
	for p in 2 4; do rc=0; \
	  OMP_NUM_THREADS=$$p $(B)/split-broken 40 40 5 >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1; \
	  grep -qx 'FAIL: the threaded result differs from the serial result' $(B)/err; done
	for a in "2 9 1" "9 9" "9 9 0" "9 9x 1" "-9 9 1"; do \
	  rc=0; $(B)/split $$a 2>$(B)/err || rc=$$?; test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done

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
