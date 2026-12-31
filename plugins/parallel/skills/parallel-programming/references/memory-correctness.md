# Memory correctness: Valgrind and sanitizers

## Contents

- Which tool
- Valgrind memcheck
- Sanitizers
- Under MPI
- Common bugs and their fixes

## Which tool

- **Valgrind memcheck:** no rebuild needed beyond `-g`, finds uninitialized reads that
  sanitizers miss (except MSan), slow (10 to 50 times). Linux; on macOS it is not usable.
- **AddressSanitizer (`-fsanitize=address`):** out-of-bounds (heap, stack, global),
  use-after-free, leaks (LeakSanitizer, on by default on Linux). About 2 times slower.
- **UndefinedBehaviorSanitizer (`-fsanitize=undefined`):** signed overflow, bad shifts,
  misaligned access. Combine with ASan.
- **ThreadSanitizer (`-fsanitize=thread`):** data races. Not with ASan. OpenMP code needs
  clang with Archer loaded, or correct code shows races too: see `openmp.md`.
- **MemorySanitizer:** uninitialized reads, Clang only, needs every library rebuilt.
- Intel Inspector is discontinued (end of life); Intel recommends sanitizers instead.
- ASan and Valgrind cannot run on the same binary: keep two builds.

## Valgrind memcheck

- Build with `-g -O0`. At `-O1` and above the compiler may delete or fold the faulty code
  and Valgrind reports nothing; at `-Og` it can still miss uninitialized values.
- Run: `valgrind --leak-check=full --track-origins=yes --error-exitcode=99 ./app args`.
  - `--error-exitcode` makes errors fail a script or `make` target; without it Valgrind exits
    with the program's status. Pick a code the program never uses (not 1), so a test that
    expects Valgrind to flag a bug cannot pass on an ordinary program failure.
  - `--track-origins=yes` shows where an uninitialized value was created.
- Read uninitialized-value reports correctly: "Conditional jump or move depends on
  uninitialised value(s)" appears where the value first decides a branch or a system call,
  not where it was copied. Follow the origin trace back.

## Sanitizers

- Build: `-g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined`, the same flags when
  linking.
- UBSan only prints a report and exits 0 by default, so undefined behavior does not fail a
  test run. Always set `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` or build with
  `-fno-sanitize-recover=all`.
- ASan stops on the first error with exit code 1; `ASAN_OPTIONS=exitcode=<n>` sets a distinct
  code for tests. `abort_on_error=1` aborts instead (signal, exit 134) and ignores `exitcode`.
- Compile-time help: `-Wall -Wextra`, GCC's `-Wstringop-overflow` (on by default) and
  `-fanalyzer` (GCC static analysis), `clang-tidy`, `cppcheck`.

Tested example: `examples/memory-check/` (Makefile with `valgrind` and `asan` targets; the test
requires both tools to reject the buggy program with their own exit codes).

## Under MPI

- Valgrind goes after the launcher: `mpirun -n 4 valgrind [options] ./app`. With
  `valgrind mpirun ...` you check the launcher, not your ranks.
- One log per rank: `--log-file=vg.%p.log` (process ID) or
  `--log-file=vg.%q{OMPI_COMM_WORLD_RANK}.log` (Open MPI rank; `PMI_RANK` for MPICH).
- Reports from inside the MPI library are mostly internals or false positives. Use the
  suppression file Open MPI ships (`<prefix>/share/openmpi/openmpi-valgrind.supp`) with
  `--suppressions=...`, and focus on stacks that reach your own source files.
- ASan also works under `mpirun`; set `ASAN_OPTIONS=log_path=asan` for per-process logs.
- If ASan crashes inside `MPI_Init`, try an empty MPI program. If that crashes too, the library is the
  cause. With Open MPI 6.0 (release candidate) and UCX, leaving out UCX helped here:
  `mpirun --mca pml ob1 --mca btl self,sm --mca osc ^ucx`.

## Common bugs and their fixes

- Off by one: `for (i = 0; i <= n; i++)` on an `n`-element array. Use `< n`.
- String copies: allocate `strlen(s) + 1` bytes for the terminating NUL, or use `strdup`
  (standard in C23, POSIX before). `strncpy(dst, src, n)` does not add the NUL when `src` is
  long; it is not a fix on its own.
- Check every `malloc` result; free what you allocate.
- "It works on my machine" with an overflow is undefined behavior that happened not to crash.
