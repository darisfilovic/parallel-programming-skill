# Builds and tests every example. Run: make -C <this directory> test
# Open MPI refuses more ranks than cores unless told to oversubscribe; CI runners are small.
SUBDIRS = wall-timer mpi-reduce memory-check ctest-tolerance triad-bandwidth roofline peak-memory callgrind-hotspot malloc2d layout-aos-soa cache-conflict global-sum spatial-hash prefix-scan simd-loops simd-dependence simd-kahan omp-scope
# Detect the implementation from the same launcher the sub-makes use (MPIEXEC). Open MPI 4
# prints "mpiexec (OpenRTE) 4.x", Open MPI 5 and later "mpiexec (Open MPI) 5.x".
export MPIEXEC ?= mpiexec
OPENMPI := $(shell $(MPIEXEC) --version 2>/dev/null | grep -E 'Open MPI|OpenRTE' >/dev/null && echo yes)
ifeq ($(OPENMPI),yes)
export MPIEXEC_PREFLAGS ?= --oversubscribe
endif

.PHONY: test clean simd-clang $(SUBDIRS)
test: $(SUBDIRS) simd-clang
# BUILD_ROOT (optional, absolute) puts each example's build in its own subdirectory there,
# so a run can start from an empty directory.
$(SUBDIRS):
	$(MAKE) -C $@ test $(if $(BUILD_ROOT),BUILD=$(BUILD_ROOT)/$@)

# gcc and clang vectorize different loops, and some wrong pragmas fail only with one of them.
SIMD_DIRS = simd-loops simd-dependence simd-kahan
simd-clang: $(SIMD_DIRS)
	@if command -v clang >/dev/null; then \
	  for d in $(SIMD_DIRS); do \
	    $(MAKE) -C $$d test CC=clang BUILD=$(if $(BUILD_ROOT),$(BUILD_ROOT)/$$d-clang,build/clang) || exit 1; done; \
	else echo "SKIPPED: clang not found, SIMD examples tested with gcc only"; fi

clean:
	for d in $(SUBDIRS); do $(MAKE) -C $$d clean || exit 1; done
