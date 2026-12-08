# Builds and tests every example. Run: make -C <this directory> test
# Open MPI refuses more ranks than cores unless told to oversubscribe; CI runners are small.
SUBDIRS = wall-timer mpi-reduce memory-check ctest-tolerance
# Detect the implementation from the same launcher the sub-makes use (MPIEXEC).
export MPIEXEC ?= mpiexec
OPENMPI := $(shell $(MPIEXEC) --version 2>/dev/null | grep 'Open MPI' >/dev/null && echo yes)
ifeq ($(OPENMPI),yes)
export MPIEXEC_PREFLAGS ?= --oversubscribe
endif

.PHONY: test clean $(SUBDIRS)
test: $(SUBDIRS)
# BUILD_ROOT (optional, absolute) puts each example's build in its own subdirectory there,
# so a run can start from an empty directory.
$(SUBDIRS):
	$(MAKE) -C $@ test $(if $(BUILD_ROOT),BUILD=$(BUILD_ROOT)/$@)

clean:
	for d in $(SUBDIRS); do $(MAKE) -C $$d clean || exit 1; done
