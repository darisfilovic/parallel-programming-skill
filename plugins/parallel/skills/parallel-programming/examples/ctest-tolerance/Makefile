CMAKE ?= cmake
CTEST ?= ctest
MPIEXEC_PREFLAGS ?=
BUILD ?= build

.PHONY: all test clean
all:
	$(CMAKE) -S . -B $(BUILD) -DMPIEXEC_PREFLAGS="$(MPIEXEC_PREFLAGS)"
	$(CMAKE) --build $(BUILD)

test: all
	$(CTEST) --test-dir $(BUILD) --output-on-failure --no-tests=error

clean:
	rm -rf $(BUILD)
