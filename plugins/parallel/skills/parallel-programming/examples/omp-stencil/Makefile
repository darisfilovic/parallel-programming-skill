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
# A lost barrier can hang; the timeout turns that into a failure.
RUN = timeout 60 env
comma := ,

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(RUN) $(3) >/dev/null 2>$(B)/err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/err || { cat $(B)/err; echo "missing $(2): $(3)" >&2; exit 1; }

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
	$(RUN) OMP_NUM_THREADS=4 $(B)/stencil
	for p in 1 2 3; do $(RUN) OMP_NUM_THREADS=$$p $(B)/stencil 101 67 51 >/dev/null; done
	# These builds also check that every version really used the whole team.
	for a in "4 20 20 10" "2 9 9 5" "7 5 9 4"; do set -- $$a; \
	  $(RUN) OMP_DYNAMIC=false OMP_NUM_THREADS=$$1 $(B)/stencil-delay $$2 $$3 $$4 >/dev/null; done
	$(call expect_fail,1,'^FAIL: loop used 1 threads$(comma) expected 4$$',OMP_THREAD_LIMIT=1 OMP_NUM_THREADS=4 $(B)/stencil-delay 20 20 2)
	# More threads than rows, one interior row, odd and even iteration counts.
	for a in "3 3 1" "3 9 1" "3 9 2" "5 3 7" "40 33 20"; do $(RUN) OMP_NUM_THREADS=7 $(B)/stencil-san $$a >/dev/null; done
	$(call expect_fail,1,'^FAIL: region differs from the serial result$$',OMP_NUM_THREADS=4 $(B)/stencil-broken 20 20 10)
	# The limit lets the first array succeed and a later one fail.
	(ulimit -v 5000000; $(call expect_fail,3,'^allocation failed for 20000 x 20000$$',OMP_NUM_THREADS=2 $(B)/stencil 20000 20000 1))
	for a in "2 9 1" "9 9" "9 9 0" "9 9x 1" "-9 9 1" "9 20001 1"; do $(call expect_fail,2,'^usage: ',$(B)/stencil $$a); done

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
