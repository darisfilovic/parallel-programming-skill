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

# 4 rank counts + 7 rejection cases + launch failure + numcmp unit cases = 13 tests. The
# count check stops a test from silently dropping out of the list.
NTESTS = 13
test: all
	n="$$($(CTEST) --test-dir $(BUILD) -N | sed -n 's/^Total Tests: //p')"; \
	test "$$n" = "$(NTESTS)" || { echo "expected $(NTESTS) tests, found '$$n'" >&2; exit 1; }
	$(CTEST) --test-dir $(BUILD) --output-on-failure --no-tests=error

clean:
	rm -rf $(BUILD)
