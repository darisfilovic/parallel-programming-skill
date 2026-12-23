# Task-parallel pairwise sum with a cutoff. The task count is checked, the timing is only printed.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# _POSIX_C_SOURCE for clock_gettime under -std=c17.
OPTS = -fopenmp -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))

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
	OMP_NUM_THREADS=4 $(B)/tasks
	for p in 1 2 7; do OMP_NUM_THREADS=$$p $(B)/tasks-count 1000003 >/dev/null; done
	for n in 1 2 7 8 9 1000 65536 65537 131073 1000003; do OMP_NUM_THREADS=4 $(B)/tasks-san $$n >/dev/null; done
	rc=0; OMP_NUM_THREADS=4 $(B)/tasks-broken 1000003 >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1
	grep -qE '^FAIL: [0-9]+ tasks can move to another thread, expected 15$$' $(B)/err
	for a in "0" "-1" "5x" "268435457" "5 5"; do \
	  rc=0; $(B)/tasks $$a 2>$(B)/err || rc=$$?; test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done

# Race check with clang and Archer. ../Makefile runs it where they are installed.
include ../archer.mk
tsan:
	@mkdir -p $(B)
	clang $(TSAN) $(OPTS) tasks.c -o $(B)/tasks-tsan -lm
	$(call race_free,$(B)/tasks-tsan 1000003)

clean:
	rm -rf $(BUILD)
