# Prefix sums with OpenMP: the scan directive, a two-pass version and an order-preserving filter,
# all compared exactly with the serial result. Timings are printed, not asserted.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
# GNU make predefines CC=cc, so "?=" would never apply; for clang: make clean, then make CC=clang.
CC = gcc
CLANG := $(shell $(CC) --version | grep -i clang)
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Werror -std=c17
# gcc warns about its own temporaries for the inscan reduction (13 at -O2, 16 at -O1), so the
# warning is off here. Every result is compared with the serial one.
NOWARN = $(if $(CLANG),,-Wno-maybe-uninitialized)
SAN = -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
# _POSIX_C_SOURCE for clock_gettime under -std=c17.
DEFS = -D_POSIX_C_SOURCE=200809L
BUILD ?= build
B = $(abspath $(BUILD))

.PHONY: all test clean
all: $(addprefix $(BUILD)/,scan scan-san scan-faults scan-broken)

$(BUILD)/scan: scan.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(NOWARN) $(DEFS) -fopenmp $< -o $@ -lm

# Test-only builds: sanitizers, allocation fault injection, one wrong element.
$(BUILD)/scan-san: scan.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(NOWARN) $(DEFS) -fopenmp $< -o $@ -lm

$(BUILD)/scan-faults: scan.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(NOWARN) $(DEFS) -DSCAN_TESTING -fopenmp $< -o $@ -lm

$(BUILD)/scan-broken: scan.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(NOWARN) $(DEFS) -DSCAN_BREAK -fopenmp $< -o $@ -lm

# expect_fail CODE MESSAGE CMD: CMD exits CODE and prints MESSAGE (a grep -E pattern) on stderr.
expect_fail = rc=0; $(3) >/dev/null 2>$(B)/expect.err || rc=$$?; \
	test $$rc -eq $(1) || { cat $(B)/expect.err; echo "expected exit $(1), got $$rc: $(3)" >&2; exit 1; }; \
	grep -qE $(2) $(B)/expect.err || { cat $(B)/expect.err; echo "missing $(2): $(3)" >&2; exit 1; }

test: all
	OMP_NUM_THREADS=1 $(B)/scan >/dev/null
	OMP_DYNAMIC=false OMP_NUM_THREADS=4 $(B)/scan | tee $(B)/scan4.txt
	grep -qx 'n 16777216, 4 threads' $(B)/scan4.txt
	# Two threads: each part sum exceeds 32 bits.
	OMP_NUM_THREADS=2 $(B)/scan >/dev/null
	# A smaller team than omp_get_max_threads() promises.
	OMP_THREAD_LIMIT=2 OMP_NUM_THREADS=4 $(B)/scan 1000 >/dev/null
	# Slow prefix step: fails every time if a thread does not wait for it.
	OMP_NUM_THREADS=4 $(B)/scan-faults 1000 >/dev/null
	# Fewer elements than threads, and sizes that do not divide evenly.
	for n in 1 2 3 6 7 8 1000 1001; do OMP_NUM_THREADS=7 $(B)/scan-san $$n >/dev/null || exit 1; done
	$(call expect_fail,1,'^FAIL: two pass differs from the serial result$$',$(B)/scan-broken 100)
	for a in "0" "-1" "5x" "268435457" "5 5"; do $(call expect_fail,2,'^usage: ',$(B)/scan $$a); done
	for k in 1 2 3 4; do export SCAN_FAIL_ALLOC=$$k; \
	  $(call expect_fail,3,'^allocation failed for N = 64$$',$(B)/scan-faults 64); done

clean:
	rm -rf $(BUILD)
