CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic -Werror -std=c17
BUILD ?= build

.PHONY: all test clean
all: $(BUILD)/wall_timer

$(BUILD)/wall_timer: wall_timer.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fopenmp $< -o $@

test: $(BUILD)/wall_timer
	OMP_NUM_THREADS=1 ./$(BUILD)/wall_timer
	OMP_NUM_THREADS=4 ./$(BUILD)/wall_timer

clean:
	rm -rf $(BUILD)
