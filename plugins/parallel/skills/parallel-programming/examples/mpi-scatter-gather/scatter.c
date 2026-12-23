/* Rank 0 owns an array of n doubles. Scatter it in uneven parts, square every element, reduce the
 * sum and gather the array back in the original order. Correct for every n >= 1 and any number of
 * ranks, also when some ranks get no elements.
 *
 * Only rank 0 reads the argument and broadcasts it: the pattern for input files and other data that
 * only one rank has. The decision to stop is broadcast too, so that no rank waits forever.
 *
 * Usage: mpiexec -n P scatter N    Exit 0 ok, 1 wrong result, 2 usage. */
#include <errno.h>
#include <float.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_N (1L << 26)

static void *alloc_or_abort(size_t count, size_t size)
{
    void *p = calloc(count > 0 ? count : 1, size); /* a rank may own no elements */
    if (p == NULL) {
        fprintf(stderr, "allocation of %zu elements failed\n", count);
        MPI_Abort(MPI_COMM_WORLD, 3);
    }
    return p;
}

/* Part of rank r when n elements go to p ranks: the first n % p ranks get one more. No product of
 * n and r, so nothing overflows. */
static void part(long n, int p, int r, int *count, int *first)
{
    long base = n / p, rem = n % p;
#if defined SCATTER_BREAK && SCATTER_BREAK == 1
    rem = 0; /* test-only: the classic n / p split that drops the last elements */
#endif
    *count = (int)(base + (r < rem));
    *first = (int)(r * base + (r < rem ? r : rem));
}

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int rank, nranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    long n = 0; /* 0 tells every rank to stop */
    if (rank == 0) {
        char *end = NULL;
        errno = 0;
        if (argc == 2)
            n = strtol(argv[1], &end, 10);
        if (argc != 2 || errno != 0 || end == argv[1] || *end != '\0' || n < 1 || n > MAX_N) {
            fprintf(stderr, "usage: %s N(1..%ld)\n", argv[0], MAX_N);
            n = 0;
        }
    }
    MPI_Bcast(&n, 1, MPI_LONG, 0, MPI_COMM_WORLD);
    if (n == 0) {
        MPI_Finalize();
        return 2;
    }

    /* Counts, displacements and the full array matter only on the root; NULL elsewhere. */
    int *counts = NULL, *displs = NULL;
    double *all = NULL;
    if (rank == 0) {
        counts = alloc_or_abort((size_t)nranks, sizeof *counts);
        displs = alloc_or_abort((size_t)nranks, sizeof *displs);
        all = alloc_or_abort((size_t)n, sizeof *all);
        for (int r = 0; r < nranks; r++)
            part(n, nranks, r, &counts[r], &displs[r]);
        for (long i = 0; i < n; i++)
            all[i] = (double)i;
    }
    int count, first;
    part(n, nranks, rank, &count, &first);
    double *mine = alloc_or_abort((size_t)count, sizeof *mine);

    MPI_Scatterv(all, counts, displs, MPI_DOUBLE, mine, count, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    double sum = 0.0, total = 0.0;
    for (int i = 0; i < count; i++) {
        mine[i] *= mine[i];
        sum += mine[i];
    }
#if defined SCATTER_BREAK && SCATTER_BREAK == 2
    sum = rank == 0 ? sum : 0.0; /* test-only: right array, wrong sum */
#endif
    MPI_Reduce(&sum, &total, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Gatherv(mine, count, MPI_DOUBLE, all, counts, displs, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    int bad = 0;
    if (rank == 0) {
        for (long i = 0; i < n; i++)
            bad |= all[i] != (double)i * (double)i;
        double m = (double)n, exact = (m - 1.0) * m * (2.0 * m - 1.0) / 6.0;
        double diff = total > exact ? total - exact : exact - total;
        bad |= !(diff <= m * DBL_EPSILON * exact); /* rounding grows at most with n */
        if (bad)
            fprintf(stderr, "FAIL: wrong array or sum\n");
        else
            printf("ok: n %ld, %d ranks, sum %.17g\n", n, nranks, total);
    }
    MPI_Bcast(&bad, 1, MPI_INT, 0, MPI_COMM_WORLD);
    free(mine);
    free(all);
    free(counts);
    free(displs);
    MPI_Finalize();
    return bad;
}
