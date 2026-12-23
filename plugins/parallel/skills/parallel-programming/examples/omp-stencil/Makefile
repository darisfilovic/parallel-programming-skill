# Stencil from loop-level to high-level OpenMP, compared bit for bit with the serial result.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CFLAGS ?= -O3 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
SAN = -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# The comparison is exact, so keep fused multiply-add from rounding one version differently.
# _POSIX_C_SOURCE is for clock_gettime and nanosleep under -std=c17.
OPTS = -fopenmp -ffp-contract=off -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))

.PHONY: all test tsan clean
all: $(addprefix $(B)/,stencil stencil-san stencil-delay stencil-broken)

$(B)/stencil: stencil.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) $< -o $@ -lm

$(B)/stencil-san: stencil.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(SAN) $(OPTS) $< -o $@ -lm

# Test-only builds: a slow swap (harmless in the correct code), and the same without the barrier.
$(B)/stencil-delay: stencil.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) -DSTENCIL_TESTING $< -o $@ -lm

$(B)/stencil-broken: stencil.c
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(OPTS) -DSTENCIL_TESTING -DSTENCIL_BREAK $< -o $@ -lm

test: all
	OMP_NUM_THREADS=4 $(B)/stencil
	for p in 1 2 3; do OMP_NUM_THREADS=$$p $(B)/stencil 101 67 51 >/dev/null; done
	OMP_NUM_THREADS=4 $(B)/stencil-delay 20 20 10 >/dev/null
	# More threads than rows, one interior row, odd and even iteration counts.
	for a in "3 3 1" "3 9 2" "5 3 7" "40 33 20"; do OMP_NUM_THREADS=7 $(B)/stencil-san $$a >/dev/null; done
	rc=0; OMP_NUM_THREADS=4 $(B)/stencil-broken 20 20 10 >/dev/null 2>$(B)/err || rc=$$?; test $$rc -eq 1
	grep -qx 'FAIL: region differs from the serial result' $(B)/err
	for a in "2 9 1" "9 9" "9 9 0" "9 9x 1" "-9 9 1" "9 20001 1"; do \
	  rc=0; $(B)/stencil $$a 2>$(B)/err || rc=$$?; test $$rc -eq 2; grep -q '^usage: ' $(B)/err; done

# Race check with clang and Archer. ../Makefile runs it where they are installed.
include ../archer.mk
tsan:
	@mkdir -p $(B)
	clang $(TSAN) $(OPTS) stencil.c -o $(B)/stencil-tsan -lm
	clang $(TSAN) $(OPTS) -DSTENCIL_BREAK stencil.c -o $(B)/stencil-tsan-broken -lm
	$(call race_free,$(B)/stencil-tsan 40 40 20)
	$(call has_race,$(B)/stencil-tsan-broken 40 40 20)

clean:
	rm -rf $(BUILD)
