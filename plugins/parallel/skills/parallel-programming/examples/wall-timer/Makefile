# GNU make predefines CC=cc, so "?=" would never apply; override with make CC=clang.
CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Werror -std=c17
BUILD ?= build

.PHONY: all test clean
all: $(BUILD)/wall_timer

$(BUILD)/wall_timer: wall_timer.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fopenmp $< -o $@

test: $(BUILD)/wall_timer
	OMP_NUM_THREADS=1 $(abspath $(BUILD))/wall_timer
	OMP_NUM_THREADS=4 $(abspath $(BUILD))/wall_timer

clean:
	rm -rf $(BUILD)
