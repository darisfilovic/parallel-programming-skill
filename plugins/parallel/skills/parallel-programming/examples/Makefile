# Builds and tests every example. Run: make -C <this directory> test
# Open MPI refuses more ranks than cores unless told to oversubscribe; CI runners are small.
SUBDIRS = wall-timer mpi-reduce memory-check ctest-tolerance triad-bandwidth roofline peak-memory callgrind-hotspot malloc2d layout-aos-soa cache-conflict global-sum spatial-hash prefix-scan simd-loops simd-dependence simd-kahan omp-scope omp-stencil omp-split-stencil omp-temporal-blocking omp-tasks mpi-sendrecv mpi-scatter-gather mpi-ghost-exchange mpi-hybrid-stencil mpi-wordcount mpi-io-block slurm-restart omp-target-stencil cuda-stencil
# Detect the implementation from the same launcher the sub-makes use (MPIEXEC). Open MPI 4
# prints "mpiexec (OpenRTE) 4.x", Open MPI 5 and later "mpiexec (Open MPI) 5.x".
export MPIEXEC ?= mpiexec
OPENMPI := $(shell $(MPIEXEC) --version 2>/dev/null | grep -E 'Open MPI|OpenRTE' >/dev/null && echo yes)
ifeq ($(OPENMPI),yes)
export MPIEXEC_PREFLAGS ?= --oversubscribe
endif

.PHONY: test clean simd-clang omp-clang $(SUBDIRS)
test: $(SUBDIRS) simd-clang omp-clang
# BUILD_ROOT (optional, absolute) puts each example's build in its own subdirectory there,
# so a run can start from an empty directory.
$(SUBDIRS):
	$(MAKE) -C $@ test $(if $(BUILD_ROOT),BUILD=$(BUILD_ROOT)/$@ SKIP_LOG=$(BUILD_ROOT)/skipped.txt)

# scripts/check.sh repeats the skipped tests at the end, so that they are not lost in the output.
NOTE_SKIP = $(if $(BUILD_ROOT),| tee -a $(BUILD_ROOT)/skipped.txt)

# gcc and clang vectorize different loops, and some wrong pragmas fail only with one of them.
SIMD_DIRS = simd-loops simd-dependence simd-kahan
simd-clang: $(SIMD_DIRS)
	@if command -v clang >/dev/null; then \
	  for d in $(SIMD_DIRS); do \
	    $(MAKE) -C $$d test CC=clang BUILD=$(if $(BUILD_ROOT),$(BUILD_ROOT)/$$d-clang,build/clang) || exit 1; done; \
	else echo "SKIPPED: clang not found, SIMD examples tested with gcc only" $(NOTE_SKIP); fi

# The second OpenMP runtime (libomp), and race checks with ThreadSanitizer and Archer. A race check
# that vanishes silently is worse than none, so CI sets REQUIRE_ARCHER=1.
OMP_DIRS = omp-stencil omp-split-stencil omp-temporal-blocking omp-tasks
include archer.mk
omp-clang: $(OMP_DIRS)
	@if test -f "$(ARCHER)"; then \
	  for d in $(OMP_DIRS); do \
	    $(MAKE) -C $$d test tsan CC=clang BUILD=$(if $(BUILD_ROOT),$(BUILD_ROOT)/$$d-clang,build/clang) || exit 1; done; \
	elif test -n "$(REQUIRE_ARCHER)"; then echo "clang with libomp and Archer is required" >&2; exit 1; \
	else echo "SKIPPED: clang with libomp and Archer not found, OpenMP race checks not run" $(NOTE_SKIP); fi

clean:
	for d in $(SUBDIRS); do $(MAKE) -C $$d clean || exit 1; done
