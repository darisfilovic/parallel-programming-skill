# CUDA stencil. Needs nvcc to build and an NVIDIA GPU to run; without them the test is skipped, and says so.
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -ec
NVCC ?= nvcc
# Generate code for the GPUs that are used: ARCH='-arch=sm_90', or several with -gencode.
ARCH ?=
NVCCFLAGS ?= -O3 -std=c++17 -Xcompiler=-Wall,-Wextra
BUILD ?= build
# The top-level Makefile passes a file that collects the skips. REQUIRE_GPU=1 makes a skip a failure.
SKIP_LOG ?= /dev/null

.PHONY: all test run-tests clean
all: $(BUILD)/stencil $(BUILD)/stencil-broken
$(BUILD)/stencil: stencil.cu
	@mkdir -p $(BUILD)
	$(NVCC) $(NVCCFLAGS) $(ARCH) $< -o $@
$(BUILD)/stencil-broken: stencil.cu
	@mkdir -p $(BUILD)
	$(NVCC) $(NVCCFLAGS) $(ARCH) -DSTENCIL_BREAK $< -o $@

test:
	@if ! command -v $(NVCC) >/dev/null; then \
	  echo "SKIPPED: nvcc not found, CUDA example not built" | tee -a $(SKIP_LOG); test -z "$(REQUIRE_GPU)"; \
	elif ! why=$$(nvidia-smi -L 2>&1); then $(MAKE) all; \
	  echo "SKIPPED: no usable NVIDIA GPU, CUDA example built but not run: $$why" | tee -a $(SKIP_LOG); \
	  test -z "$(REQUIRE_GPU)"; \
	else $(MAKE) all && $(MAKE) run-tests; fi

# Separate, so that a binary built in a container can be tested on the host.
run-tests:
	$(BUILD)/stencil 1000 200
	$(BUILD)/stencil 3 1
	$(BUILD)/stencil 35 7
	rc=0; $(BUILD)/stencil-broken 1000 5 2>$(BUILD)/err.txt || rc=$$?; test $$rc -eq 1
	grep -q '^FAIL: ' $(BUILD)/err.txt
	for a in "" "2 5" "10 0" "10" "10x 5"; do \
	  rc=0; $(BUILD)/stencil $$a 2>/dev/null || rc=$$?; test $$rc -eq 2 || { echo "accepted: $$a" >&2; exit 1; }; done

clean:
	rm -rf $(BUILD)
