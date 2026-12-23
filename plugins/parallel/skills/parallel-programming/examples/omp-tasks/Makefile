# Task-parallel pairwise sum with a cutoff. The task count is checked, the timing is only printed.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# _POSIX_C_SOURCE for clock_gettime and nanosleep under -std=c17.
OPTS = -fopenmp -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))
# A lost barrier can hang; the timeout turns that into a failure.
RUN = timeout 60 env
comma := ,

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(RUN) $(3) >/dev/null 2>$(B)/err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/err || { cat $(B)/err; echo "missing $(2): $(3)" >&2; exit 1; }

.PHONY: all test tsan clean
all: $(addprefix $(B)/,tasks tasks-san tasks-count tasks-broken)

$(B)/tasks: tasks.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) $< -o $@ -lm

$(B)/tasks-san: tasks.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(SAN) $(OPTS) -DTASKS_COUNT $< -o $@ -lm

# Test-only builds: count the tasks that can run on another thread, and an inverted final clause.
$(B)/tasks-count: tasks.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) -DTASKS_COUNT $< -o $@ -lm

$(B)/tasks-broken: tasks.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) -DTASKS_COUNT -DTASKS_BREAK $< -o $@ -lm

test: all
	$(RUN) OMP_NUM_THREADS=4 $(B)/tasks
	for p in 1 2 7; do $(RUN) OMP_DYNAMIC=false OMP_NUM_THREADS=$$p $(B)/tasks-count 1000003 >/dev/null; done
	for n in 1 2 7 8 9 1000 65536 65537 131073 1000003; do \
	  $(RUN) OMP_DYNAMIC=false OMP_NUM_THREADS=4 $(B)/tasks-san $$n >/dev/null; done
	$(call expect_fail,1,'^FAIL: [0-9]+ tasks can move to another thread$(comma) expected 15$$',OMP_NUM_THREADS=4 $(B)/tasks-broken 1000003)
	$(call expect_fail,1,'^FAIL: a team of 1 threads$(comma) expected 4$$',OMP_THREAD_LIMIT=1 OMP_NUM_THREADS=4 $(B)/tasks-count 1000003)
	(ulimit -v 1000000; $(call expect_fail,3,'^allocation failed for N = 268435456$$',OMP_NUM_THREADS=2 $(B)/tasks 268435456))
	for a in "0" "-1" "5x" "268435457" "5 5"; do $(call expect_fail,2,'^usage: ',$(B)/tasks $$a); done

# Race check with clang and Archer. ../Makefile runs it where they are installed.
include ../archer.mk
tsan:
	@mkdir -p $(B)
	clang $(TSAN) $(OPTS) tasks.c -o $(B)/tasks-tsan -lm
	$(call race_free,$(B)/tasks-tsan 1000003)

clean:
	rm -rf $(BUILD)
