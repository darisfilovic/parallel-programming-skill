CMAKE ?= cmake
CTEST ?= ctest
MPIEXEC ?= mpiexec
MPIEXEC_PREFLAGS ?=
BUILD ?= build

.PHONY: all test clean
# Configure with the same launcher the other examples use, so FindMPI cannot pick another.
all:
	exe="$$(command -v $(MPIEXEC))" || { echo "$(MPIEXEC) not found" >&2; exit 1; }; \
	$(CMAKE) -S . -B $(BUILD) -DMPIEXEC_EXECUTABLE="$$exe" -DMPIEXEC_PREFLAGS="$(MPIEXEC_PREFLAGS)"
	$(CMAKE) --build $(BUILD)

test: all
	$(CTEST) --test-dir $(BUILD) --output-on-failure --no-tests=error

clean:
	rm -rf $(BUILD)
