# OpenMP offload. `make test` needs no GPU: the loops fall back to the host, which checks the code but
# not the offloading. `make test-gpu` was run with clang 18 on an NVIDIA GPU; gcc and nvc offloading was
# not. Host builds with clang need HOST_ONLY=-lomptarget. With an offload compiler run, for example:
#   make test-gpu CC=gcc-14 OFFLOAD='-foffload=nvptx-none -foffload-options=-lm'
#   make test-gpu CC=clang OFFLOAD='-fopenmp-targets=nvptx64-nvidia-cuda --offload-arch=sm_80'
#   make test-gpu CC=nvc CFLAGS='-O3' OMP=-mp=gpu
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11
OMP ?= -fopenmp
OFFLOAD ?=
# Only gcc knows this flag; clang and nvc build for the host unless told otherwise.
HOST_ONLY ?= $(if $(findstring Free Software,$(shell $(CC) --version 2>/dev/null)),-foffload=disable)
BUILD ?= build
SKIP_LOG ?= /dev/null

.PHONY: all test test-gpu clean
all: $(BUILD)/stencil
$(BUILD)/stencil: stencil.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(OMP) $(HOST_ONLY) $< -o $@ -lm

test: all
	$(BUILD)/stencil 200 100 | tee $(BUILD)/out.txt
	grep -qx 'ok: 200 x 200, 100 steps on the host' $(BUILD)/out.txt
	$(BUILD)/stencil 3 1
	rc=0; $(BUILD)/stencil 200 10 gpu 2>$(BUILD)/err.txt || rc=$$?; test $$rc -eq 1
	grep -q 'FAIL: no device' $(BUILD)/err.txt
	for a in "" "2 5" "10 0" "10x 5" "10 5 cpu" "10 5 gpu 1"; do \
	  rc=0; $(BUILD)/stencil $$a 2>/dev/null || rc=$$?; test $$rc -eq 2 || { echo "accepted: $$a" >&2; exit 1; }; done
	@echo "SKIPPED: OpenMP offloading not tested, the loops ran on the host (make test-gpu)" | tee -a $(SKIP_LOG)

test-gpu:
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(OMP) $(OFFLOAD) stencil.c -o $(BUILD)/stencil-gpu -lm
	OMP_TARGET_OFFLOAD=MANDATORY $(BUILD)/stencil-gpu 2000 200 gpu

clean:
	rm -rf $(BUILD)
