# Temporal blocking of a stencil, compared bit for bit with plain sweeps.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# The comparison is exact, so keep fused multiply-add from rounding one version differently.
OPTS = -fopenmp -ffp-contract=off
BUILD ?= build
B = $(abspath $(BUILD))
RUN = timeout 60 env

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(RUN) $(3) >/dev/null 2>$(B)/err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/err || { cat $(B)/err; echo "missing $(2): $(3)" >&2; exit 1; }

.PHONY: all test tsan bench clean
all: $(addprefix $(B)/,blocked blocked-san blocked-broken)

$(B)/blocked: blocked.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) $< -o $@

$(B)/blocked-san: blocked.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(SAN) $(OPTS) $< -o $@

# Test-only build: the border of a tile is one cell too thin.
$(B)/blocked-broken: blocked.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) -DBLOCKED_BREAK $< -o $@

# Arguments: NJ NI STEPS DEPTH TILE_J TILE_I. The small cases have tiles thinner than the depth,
# tiles that do not divide the grid, a step count that is no multiple of the depth, a single tile
# larger than the grid, and more threads than tiles.
test: all
	$(RUN) OMP_NUM_THREADS=4 $(B)/blocked
	for a in "3 3 1 1 1 1" "3 9 1 4 2 2" "17 23 13 4 5 6" "40 33 20 8 3 3" "50 41 7 100 100 100"; do \
	  for t in 1 2 7; do $(RUN) OMP_NUM_THREADS=$$t $(B)/blocked-san $$a >$(B)/out || { cat $(B)/out; exit 1; }; \
	    grep -qx 'ok: both versions match the serial result bit for bit' $(B)/out || { cat $(B)/out; exit 1; }; done; done
	$(call expect_fail,1,'^FAIL: blocked differs from the serial result$$',OMP_NUM_THREADS=2 $(B)/blocked-broken 40 33 20 4 8 8)
	# The limit lets the grid succeed, but not the tile buffers of every thread.
	(ulimit -v 900000; $(call expect_fail,3,'^allocation of the tile buffers failed$$',OMP_NUM_THREADS=8 $(B)/blocked 3000 3000 2 2 20000 20000))
	(ulimit -v 2000000; $(call expect_fail,3,'^allocation failed for 20000 x 20000$$',$(B)/blocked 20000 20000 1 1 1 1))
	for a in "2 9 1 1 1 1" "9 9 1" "9 9 0 1 1 1" "9 9 1 0 1 1" "9 9 1 257 1 1" "9 9 1 1 0 1" "9 9 1 1 1 9x"; do \
	  $(call expect_fail,2,'^usage: ',$(B)/blocked $$a); done

# Race check with clang and Archer. ../Makefile runs it where they are installed.
include ../archer.mk
tsan:
	@mkdir -p $(B)
	clang $(TSAN) $(OPTS) blocked.c -o $(B)/blocked-tsan
	$(call race_free,$(B)/blocked-tsan 40 33 20 4 8 8)

# Not part of the tests: find the depth and tile size of this machine.
bench: $(B)/blocked
	for d in 1 4 8 16 32; do for t in "64 256" "128 512" "256 1024"; do \
	  $(RUN) $(B)/blocked 4002 4002 64 $$d $$t | grep -E 'threads$$|blocked'; done; done

clean:
	rm -rf $(BUILD)
