# Builds and tests every example. Run: make -C <this directory> test
# Open MPI refuses more ranks than cores unless told to oversubscribe; CI runners are small.
SUBDIRS = wall-timer mpi-reduce memory-check ctest-tolerance
OPENMPI := $(shell mpiexec --version 2>/dev/null | grep -q 'Open MPI' && echo yes)
ifeq ($(OPENMPI),yes)
export MPIEXEC_PREFLAGS ?= --oversubscribe
endif

.PHONY: test clean $(SUBDIRS)
test: $(SUBDIRS)
$(SUBDIRS):
	$(MAKE) -C $@ test

clean:
	for d in $(SUBDIRS); do $(MAKE) -C $$d clean || exit 1; done
