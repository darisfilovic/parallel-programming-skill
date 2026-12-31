# MPI: messages, collectives, ghost cells, hybrid runs

## Contents

- [Order of work](#order-of-work)
- [Program structure](#program-structure)
- [Point-to-point without deadlocks](#point-to-point-without-deadlocks)
- [Collectives](#collectives)
- [Reductions with your own type](#reductions-with-your-own-type)
- [Ghost cells](#ghost-cells)
- [Datatypes](#datatypes)
- [Process grids](#process-grids)
- [Hybrid MPI and OpenMP](#hybrid-mpi-and-openmp)
- [Finding bugs](#finding-bugs)
- [Versions](#versions)
- [Mistakes in the book's text and code](#mistakes-in-the-books-text-and-code)

Integer overflow, matching types and even splits: `mpi-correctness.md`. Timing:
`measuring-performance.md`. Message cost: `performance-models.md`. Statements marked "measured" come
from one desktop computer with Open MPI 6.0 (release candidate).

## Order of work

1. Decide who owns what: split the global index range, and write the local-to-global mapping once.
2. Get a one-rank run equal to the serial reference, then compare 2, 3 and more ranks with it. Use
   sizes that the ranks do not divide, and all dimensions different.
3. Use collectives where one fits, `MPI_Sendrecv` or nonblocking calls for neighbors.
4. Run the tests once with synchronous sends (below) and under a timeout.
5. Then measure: time per rank, and communication apart from computation.

## Program structure

- Fatal error on one rank: `MPI_Abort(comm, code)`. `exit()` or an early `return` on one rank can
  leave the others waiting.
- An error that every rank sees the same way (bad arguments): message on rank 0, then
  `MPI_Finalize` and the same exit code on all ranks.
- If only rank 0 can see the error (a missing input file), broadcast the decision before anything
  else, for example a size of 0. The other ranks are already waiting in the broadcast.
- The default error handler aborts the job, so return codes are only useful after
  `MPI_Comm_set_errhandler(comm, MPI_ERRORS_RETURN)`. Files are the exception: `MPI_File_*` calls
  return errors by default, so check every return code there.
- Output of different ranks mixes. Gather it and print on rank 0.
- Build with `mpicc`, `mpicxx`, `mpifort`, or CMake's `MPI::MPI_C`. Show the flags with
  `mpicc --showme` (Open MPI) or `mpicc -show` (MPICH).

## Point-to-point without deadlocks

`MPI_Send` may return early because the library buffered the message, or wait for the receive. The
standard leaves the choice to the library and calls code that needs the buffering erroneous.
Measured with two ranks that both send first: fine at 4000 bytes, stuck at 8000. The limit depends
on library, network and settings, so raising the eager limit only moves the bug.

| Pattern | Verdict |
| --- | --- |
| every rank `MPI_Recv` first | always hangs |
| every rank `MPI_Send` first | hangs above the eager limit |
| even ranks send first, odd ranks receive first | safe for pairs, easy to get wrong elsewhere |
| `MPI_Sendrecv` | safe, also in a ring and with one rank |
| `MPI_Irecv`, `MPI_Isend`, `MPI_Waitall` | safe; needed for many neighbors or overlap |

- `MPI_Sendrecv` with the same rank in a loop over the neighbors can hang: in a ring where every rank
  starts with its left neighbor, all wait for each other (measured with 3 ranks). Send to one side
  and receive from the other in each call, or post everything nonblocking.
- Post receives before sends. The message then goes straight into its buffer.
- Between a nonblocking call and its wait, do not write the send buffer and do not touch the receive
  buffer. Do not free either.
- Complete every request. `MPI_Request_free` on an active send is legal but strongly discouraged by
  the standard: you never learn when the buffer may be reused. On a receive, never do it.
- A missing neighbor is `MPI_PROC_NULL`: the call does nothing, so no `if` is needed.
- Give each direction its own tag. In a periodic grid with one or two ranks in a dimension, both
  neighbors are the same rank and only the tag tells the messages apart.
- The receive count may be larger than the message, never smaller. `MPI_Get_count` gives the real
  one.

## Collectives

- All ranks of the communicator call the same collectives in the same order with the same root. A
  rank that skips one is an error: often a hang, but a broadcast root may just continue.
- Only `MPI_Barrier` synchronizes. Others may or may not; never use them for ordering.
- Pick by need: `MPI_Bcast` (same data to all), `MPI_Scatterv` and `MPI_Gatherv` (uneven parts),
  `MPI_Reduce` or `MPI_Allreduce`, `MPI_Exscan` (offsets), `MPI_Alltoallv` (transposes, FFT,
  sorting).
- `MPI_Allreduce` in every iteration limits scaling. Combine several values into one call, or test
  convergence every few iterations.
- The parts are uneven unless `p` divides `n`. Then use the `v` calls. Counts and displacements are
  in elements, not bytes, and matter only on the root; for `MPI_Scatterv` and `MPI_Gatherv`;
  pass NULL elsewhere. `MPI_Allgatherv` and `MPI_Alltoallv` need them on every rank. A count
  of 0 is fine.
- `MPI_MINLOC` and `MPI_MAXLOC` need a pair type (`MPI_DOUBLE_INT`) and a matching struct, not
  `MPI_DOUBLE`.
- Send and receive buffers must not overlap. To reduce into the same variable pass
  `MPI_IN_PLACE`: on every rank for `MPI_Allreduce`, only on the root for `MPI_Reduce`.
- Rank 0 as owner of the whole array limits the problem to the memory of one node. Let each rank
  create or read its own part; scatter only small inputs.
- Read a small input file on rank 0 and broadcast the length, then the content, in one piece.

Tested example: `examples/mpi-scatter-gather/`. Counting or grouping by key: `mapreduce.md`.

## Reductions with your own type

`MPI_Type_contiguous(2, MPI_DOUBLE, &t)`, commit, `MPI_Op_create(f, commute, &op)`; free both before
`MPI_Finalize`. The function gets `int *len` and must loop over `*len` elements. A function that
handles only the first one passes every test with a count of 1. Test it alone with
`MPI_Reduce_local`. Compensated and reproducible sums: `global-sums.md`.

## Ghost cells

Ghost cells hold copies of the neighbors' edge cells, `h` deep. For real cells `0..n-1`:

| | send | receive |
| --- | --- | --- |
| lower neighbor | `0 .. h-1` | `-h .. -1` |
| upper neighbor | `n-h .. n-1` | `n .. n+h-1` |

- The upper send starts at `n - h`. `n - 1` is right only for `h = 1`, so test with `h = 2`.
- **Edges and corners** (box stencils): exchange one dimension, **wait**, then exchange the next one
  including the ghost cells just received. All dimensions at once leave the corners stale. A star
  stencil needs no corners, so there all dimensions can go together.
- Every rank needs at least `h` cells in each split dimension. Check it with an `MPI_Allreduce`,
  so that all ranks stop together.
- Physical boundaries are separate: ghost cells outside the mesh get the boundary condition, not a
  message.
- **Test:** put the global index into every real cell and -1 into the ghost cells, exchange, compare
  every ghost cell. A smooth field or a check of the sum hides wrong cells.
- **Overlap:** post the messages, compute the cells that need no ghost data, wait, compute the rest.
  It helps only if the library makes progress meanwhile, so measure it.
- A wider halo exchanged every `h` steps saves messages but computes some cells twice.
- Do not send cells one by one; the latency of each message dominates.

Tested example: `examples/mpi-ghost-exchange/` (2D, 3D, any halo width, periodic or not).

## Datatypes

- `MPI_Type_vector` for columns, `MPI_Type_create_subarray` for any block of a 2D or 3D array,
  `MPI_Type_create_struct` with `offsetof` for structures. Commit before use, free afterwards.
- Subarray types that describe the whole local array and carry their own start take the array's
  first byte as buffer in every call. That removes pointer and byte-offset mistakes.
- The array must be one contiguous block (`data-layout.md`).
- To send several consecutive structs or columns with a count above 1, check the extent and correct
  it with `MPI_Type_create_resized`.
- Create types once, not in every time step.
- Types make code shorter. Whether they are faster than packing by hand depends on the library, the
  layout and the memory (GPU memory especially): measure.
- `MPI_BYTE` matches only `MPI_BYTE`; sending `MPI_DOUBLE` and receiving `MPI_BYTE` is an error.
  Only `MPI_PACKED` matches other types.

## Process grids

- `MPI_Dims_create` fills the zero entries of `dims` and keeps the others. It sees only the rank
  count, not the mesh: 8 ranks on 8 x 8 x 1000 cells become 2 x 2 x 2, although 1 x 1 x 8 has less
  surface (an inner rank sends 128 cells, against 4016).
- `MPI_Cart_create` with `reorder = 1` may renumber: afterwards take the rank from the new
  communicator.
- `MPI_Cart_shift(comm, dim, 1, &lo, &hi)` returns `MPI_PROC_NULL` at an open border.
- `MPI_Neighbor_alltoallw` exchanges all faces in one call. Buffer order: dimension by dimension,
  first the lower neighbor, then the upper one. Displacements are in bytes.
- In a periodic grid the block sent to the lower neighbor must arrive in the upper ghost cells, also
  when both neighbors are the same rank. Measured with a single rank: Open MPI 4.1 and 6.0 do that,
  MPICH 4.2.1 swaps the two blocks. Use point-to-point calls with tags there, or test for it.

## Hybrid MPI and OpenMP

Start with one rank per core. Add threads when ghost cells, buffers or replicated data take too much
memory per node, when the rank count limits collectives, or when each GPU has one rank. Then try one
rank per NUMA domain, and compare with pure MPI at the same core count.

| Level | Who calls MPI |
| --- | --- |
| `MPI_THREAD_SINGLE` | no other threads exist |
| `MPI_THREAD_FUNNELED` | only the main thread (outside regions, or in `masked`) |
| `MPI_THREAD_SERIALIZED` | any thread, one at a time (`single`, `critical`) |
| `MPI_THREAD_MULTIPLE` | any thread at any time |

- Call `MPI_Init_thread` and stop if `provided < required`. The levels are ordered and the library
  may give more than asked, so `!=` rejects working libraries.
- `masked` has no barrier. Put one before the MPI call and one after it, if other threads made or
  use the data.
- With `MULTIPLE`, threads that talk to the same rank need different tags or communicators.

**Binding decides the speed.** The launcher binds the rank, OpenMP then places threads inside that
set. The Open MPI 5 manual says: bound to a core for up to 2 ranks, to a package above that. Measured
with 6.0 (release candidate): one core per rank also with 3, 4 and 8 ranks, so all threads of a rank
shared one core, without a warning. Never rely on the default in a hybrid run:

```sh
export OMP_NUM_THREADS=8 OMP_PLACES=cores OMP_PROC_BIND=close
mpirun -n 4 --map-by package:PE=8 --display bind ./app   # Open MPI 5 and later: 8 cores per rank
srun -n 4 --cpus-per-task=8 --cpu-bind=cores ./app       # Slurm (not tested here)
```

- The mapped object must have at least `PE` cores: `--map-by core:PE=8` is refused.
- Oversubscribed Open MPI runs are not bound and give useless timings.
- Print the binding once, and check that the run speeds up with the number of threads.

Tested example: `examples/mpi-hybrid-stencil/` (FUNNELED, overlap, exact comparison with serial).

## Finding bugs

- **Hidden deadlock:** link `examples/mpi-sendrecv/ssend_shim.c` into the tests. It turns `MPI_Send`
  into `MPI_Ssend`, and an exchange that relies on buffering then hangs with one element.
- Run every MPI test under `timeout`, so that a deadlock is a failure and not a stuck CI job.
- Check the number of ranks in the output. If the launcher and the library do not match, every
  process runs alone as rank 0 of 1 and the tests still pass. The `mpich` package of Ubuntu 24.04
  did that here.
- MPICH in Docker fails in `MPI_Init`, or returns odd exit codes, when several jobs share the default
  64 MB of `/dev/shm`. Start the container with `--shm-size=2g`.
- A hang: attach `gdb -p <pid>` to two or more ranks and compare the stacks. Look for a collective
  that one rank skipped, a wrong tag, or a send without its receive.
- MUST (RWTH Aachen) checks types, requests, collectives and deadlocks at run time (not tested
  here).
- Memory errors: `memory-correctness.md`.
- Ranks in a Cartesian communicator: most libraries do not reorder on one node. Link
  `examples/mpi-ghost-exchange/reorder_shim.c` to test that the code does not depend on it.
- Bugs that change with the rank count: fill with global indices and compare with one rank.

## Versions

- MPI 4.0 (2021): large counts (`MPI_Send_c` and others with `MPI_Count`), persistent collectives,
  partitioned communication, sessions. MPI 5.0 (June 2025): a standard binary interface (ABI).
- Check `MPI_VERSION` and `MPI_SUBVERSION` before using them; clusters often have older libraries.
- The C++ bindings are gone since MPI 3.0; use the C interface from C++. In Fortran use `mpi_f08`.

## Mistakes in the book's text and code

Chapter 8; "measured" means that the listing was run here.

- 8.14, Kahan sum: the local loop adds the correction instead of the corrected term, so the last
  element is missing from `sum`. Measured: ten ones give 9 on 1 rank, and the right result on 2 and
  4 ranks. The operation in 8.13 also ignores `*len`.
- 8.26, 3D exchange: sends start at `isize-1`, `jsize-1`, `ksize-1`. Measured with a halo of 2:
  wrong ghost cells. Use `isize-nhalo` and so on.
- 8.25: the depth type takes `ksize` where it needs `jsize`. Measured: wrong unless both are equal.
- 8.29: with corners, `ilow` and `inum` are declared again inside the `if` and lost, and the
  vertical start uses `jlow` for a column. Measured: corners wrong.
- 8.15 adds to an uninitialized `total_time`. 8.17 computes `80000000 * rank` in `int`, which
  overflows from rank 27. 8.33 tests `provided !=` instead of `<` and exits with code 0. 8.8 frees
  an active send request.
- `exit(1)` before `MPI_Finalize` in the send and receive examples: finalize or abort instead.
- `MPI_Sendrecv` is point-to-point, not a collective. `MPI_BYTE` does not match every type.
  All-to-all calls are not rare: FFTs and sorts depend on them.
- `OMP_CPU_BIND` does not exist; use `OMP_PROC_BIND`.
