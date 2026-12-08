# MPI correctness basics

## Types and overflow

- Sums of products overflow 32-bit `int` quickly: `sum(i*i, 1..100000)` is 333338333350000, and
  `46341 * 46341` alone exceeds `INT_MAX`. Accumulate in `int64_t` and compute the product in
  64-bit (`(int64_t)i * i`, or a 64-bit loop variable).
- The MPI datatype must match the C type: `int64_t` with `MPI_INT64_T`, `long long` with
  `MPI_LONG_LONG`, `long` with `MPI_LONG`, `double` with `MPI_DOUBLE`. Passing `MPI_INT` for a
  64-bit buffer silently corrupts the result.
- A `double` sum of integers is exact only below `2^53`.
- MPI counts are `int`. For more than `INT_MAX` elements use the MPI-4 large-count `_c`
  functions (for example `MPI_Send_c`) or a derived datatype.

## Splitting work evenly

For `n` items on `p` ranks, give the first `n % p` ranks one extra item:

```c
long base = n / p, rem = n % p;
long count = base + (rank < rem);
long first = rank * base + (rank < rem ? rank : rem);   /* 0-based */
```

Every item is covered once for any `p`, also when `p > n` (some ranks get zero).

## Rank 0 only

- Only rank 0 prints results; other ranks print only errors.
- Check arguments on every rank, or broadcast the decision, so that all ranks exit the same way.
  A rank that returns early while others wait in a collective hangs the job.

Tested example: `examples/mpi-reduce/` (64-bit sum, matching type, uneven split, MIN/MAX
timing).
