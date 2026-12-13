# Contiguous 2D allocation. The test runs the checks in an optimized build, under ASan and
# UBSan, under Valgrind, and as a deliberately broken build whose rows are not contiguous.
# C and Fortran objects are linked by the Fortran driver, which adds the Fortran runtime.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c
# GNU make predefines CC=cc and FC=f77, so "?=" would never apply; override on the command line.
CC = gcc
FC = gfortran
WARN = -Wall -Wextra -Wpedantic -Wconversion -Werror
CFLAGS ?= -O2 -g $(WARN) -std=c17
FFLAGS ?= -O2 -g -Wall -Werror -std=f2018
SAN = -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined
VALGRIND = valgrind --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite \
           --track-origins=yes --quiet
BUILD ?= build
B = $(abspath $(BUILD))

# The huge allocation in the failure check must return NULL under ASan, not abort.
ASAN_ENV = ASAN_OPTIONS=allocator_may_return_null=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1

.PHONY: all test clean
all: $(B)/test2d $(B)/test2d-asan $(B)/test2d-vg $(B)/test2d-broken

$(B)/row_sums.o: row_sums.f90
	@mkdir -p $(B)
	$(FC) $(FFLAGS) -c $< -o $@

$(B)/row_sums-asan.o: row_sums.f90
	@mkdir -p $(B)
	$(FC) $(SAN) -Wall -Werror -std=f2018 -fcheck=all -c $< -o $@

# Every object has its own rule and every link lists its objects, so "make -j" and building a
# single target work from a clean directory.
$(B)/%.o: %.c malloc2d.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -c $< -o $@

$(B)/%-asan.o: %.c malloc2d.h
	@mkdir -p $(B)
	$(CC) $(SAN) $(WARN) -std=c17 -c $< -o $@

$(B)/%-vg.o: %.c malloc2d.h
	@mkdir -p $(B)
	$(CC) -g -O0 $(WARN) -std=c17 -c $< -o $@

# Broken build: rows start imax - 1 apart, so they overlap; the layout check must catch it.
$(B)/malloc2d-broken.o: malloc2d.c malloc2d.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -DMALLOC2D_BREAK_ROWS -c $< -o $@

$(B)/test2d: $(B)/malloc2d.o $(B)/test2d.o $(B)/row_sums.o
	$(FC) $^ -o $@

$(B)/test2d-asan: $(B)/malloc2d-asan.o $(B)/test2d-asan.o $(B)/row_sums-asan.o
	$(FC) $(SAN) $^ -o $@

$(B)/test2d-vg: $(B)/malloc2d-vg.o $(B)/test2d-vg.o $(B)/row_sums.o
	$(FC) $^ -o $@

$(B)/test2d-broken: $(B)/malloc2d-broken.o $(B)/test2d.o $(B)/row_sums.o
	$(FC) $^ -o $@

EXPECTED = $(B)/expected.txt
$(EXPECTED):
	@mkdir -p $(B)
	printf '%s\n' \
	  'ok layout: rows contiguous, data 64-byte aligned, 1D and 2D views agree' \
	  'ok io: whole array written and read back with one fwrite and one fread' \
	  'ok fortran: C u[j][i] is Fortran u(i+1, j+1), passed as u[0] without a copy' \
	  'ok lower: 6 rows of 1..6 values, 21 contiguous doubles' \
	  'ok vla: double (*u)[nx] = malloc(sizeof(double[ny][nx])) is one block' \
	  'ok shapes: every shape up to 17 x 9 and triangles up to 40 written and aligned' \
	  'ok failures: zero sizes, overflow and impossible sizes return NULL' > $@

test: all $(EXPECTED)
	# Each run must remove its scratch file again.
	$(B)/test2d $(B)/io.bin > $(B)/out.txt && diff $(EXPECTED) $(B)/out.txt
	test ! -e $(B)/io.bin
	$(ASAN_ENV) $(B)/test2d-asan $(B)/io.bin > $(B)/out-asan.txt && diff $(EXPECTED) $(B)/out-asan.txt
	test ! -e $(B)/io.bin
	$(VALGRIND) $(B)/test2d-vg $(B)/io.bin > $(B)/out-vg.txt 2>$(B)/vg.err; rc=$$?; \
	test $$rc -eq 0 || { cat $(B)/vg.err; echo "valgrind exit $$rc" >&2; exit 1; }
	diff $(EXPECTED) $(B)/out-vg.txt
	$(B)/test2d-broken $(B)/io.bin > /dev/null 2> $(B)/broken.err; rc=$$?; \
	test $$rc -eq 1 || { echo "broken build: expected exit 1, got $$rc" >&2; exit 1; }
	grep -qx 'FAIL: rows are not contiguous' $(B)/broken.err
	# Usage errors exit 2; an unwritable scratch path fails the I/O check with exit 1.
	$(B)/test2d >/dev/null 2>&1; rc=$$?; \
	test $$rc -eq 2 || { echo "no argument: expected exit 2, got $$rc" >&2; exit 1; }
	$(B)/test2d $(B)/no-such-dir/io.bin >/dev/null 2>$(B)/noio.err; rc=$$?; \
	test $$rc -eq 1 || { echo "bad scratch path: expected exit 1, got $$rc" >&2; exit 1; }
	grep -qx 'FAIL: cannot open the scratch file' $(B)/noio.err

clean:
	rm -rf $(BUILD)
