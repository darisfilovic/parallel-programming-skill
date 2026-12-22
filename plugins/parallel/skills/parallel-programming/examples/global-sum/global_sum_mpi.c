/* Global sums over MPI ranks, three ways:
 *   MPI_SUM       plain local sums and MPI_SUM: last digits change with the rank count
 *   dd reduce     compensated local sums and a user-defined MPI_Op on (hi, lo) pairs: errors near
 *                 one rounding, but bitwise equality is not guaranteed for every rank count
 *   fixed blocks  the global index range is cut into NBLOCKS blocks whatever the rank count; each
 *                 block is summed by one rank, and rank 0 adds the block sums in block order:
 *                 bitwise identical for any number of ranks
 * The three are run on easy data, whose error is checked, and on data that nearly cancels, where
 * only the bits are printed: there the dd reduction does change with the rank count.
 * A compensated local loop followed by MPI_SUM would lose the corrections between ranks.
 *
 * Usage: mpiexec -n P global_sum_mpi [N]  (default 2^22 elements in total). Exit 0 ok, 1 a check
 * failed, 2 bad arguments. MPI errors and failed allocations abort the job. */
#include "sums.h"

#include <errno.h>
#include <mpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define NBLOCKS 1024
#define MAX_N ((size_t)1 << 30)

/* First global element of block b; block NBLOCKS starts at n. n <= 2^30: no overflow. */
static size_t block_start(size_t b, size_t n)
{
    return b * n / NBLOCKS;
}

/* First block of rank r out of p. */
static int first_block(int r, int p)
{
    return (int)((long)r * NBLOCKS / p);
}

/* The signature is fixed by MPI_User_function, so in cannot be const. */
static void dd_sum_op(void *in, void *inout, int *len, MPI_Datatype *type)
{
    (void)type;
    const dd *a = in;
    dd *b = inout;
    for (int i = 0; i < *len; i++)
        b[i] = dd_add(a[i], b[i]);
}

static void *alloc_or_abort(size_t bytes)
{
    void *p = malloc(bytes > 0 ? bytes : 1); /* a rank may own no elements */
    if (p == NULL) {
        fprintf(stderr, "allocation of %zu bytes failed\n", bytes);
        MPI_Abort(MPI_COMM_WORLD, 3);
    }
    return p;
}

static int parse_size(const char *s, size_t *out)
{
    if (*s < '0' || *s > '9')
        return -1;
    char *end;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > SIZE_MAX)
        return -1;
    *out = (size_t)v;
    return 0;
}

/* The three sums of the distributed array x; the results are valid on rank 0. */
typedef struct {
    double plain;
    dd reduced, blocks;
} sums;

static sums all_sums(const double *x, size_t n, int rank, int nranks, MPI_Datatype dd_type,
                     MPI_Op dd_op)
{
    int b0 = first_block(rank, nranks), b1 = first_block(rank + 1, nranks);
    size_t lo = block_start((size_t)b0, n), local_n = block_start((size_t)b1, n) - lo;
    sums r = {0.0, {0.0, 0.0}, {0.0, 0.0}};

    /* 1. Plain. */
    double local = sum_plain(x, local_n);
    MPI_Reduce(&local, &r.plain, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

    /* 2. Double-double pairs through the reduction. */
    dd local_dd = sum_dd(x, local_n);
    MPI_Reduce(&local_dd, &r.reduced, 1, dd_type, dd_op, 0, MPI_COMM_WORLD);

    /* 3. One partial sum per fixed global block, combined in block order. */
    dd *mine = alloc_or_abort((size_t)(b1 - b0) * sizeof *mine);
    for (int b = b0; b < b1; b++) {
        size_t s = block_start((size_t)b, n), e = block_start((size_t)b + 1, n);
        mine[b - b0] = sum_dd(x + (s - lo), e - s);
    }
    dd *all = NULL;
    int *counts = NULL, *displs = NULL;
    if (rank == 0) {
        all = alloc_or_abort(NBLOCKS * sizeof *all);
        counts = alloc_or_abort((size_t)nranks * sizeof *counts);
        displs = alloc_or_abort((size_t)nranks * sizeof *displs);
        for (int k = 0; k < nranks; k++) {
            displs[k] = first_block(k, nranks);
            counts[k] = first_block(k + 1, nranks) - displs[k];
        }
    }
    MPI_Gatherv(mine, b1 - b0, dd_type, all, counts, displs, dd_type, 0, MPI_COMM_WORLD);
    if (rank == 0)
        for (int b = 0; b < NBLOCKS; b++)
            r.blocks = dd_add(r.blocks, all[b]);
    free(mine);
    free(all);
    free(counts);
    free(displs);
    return r;
}

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int rank, nranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    /* Every rank parses the same arguments, so all of them leave the same way. */
    size_t n = (size_t)1 << 22;
    if (argc > 2 || (argc > 1 && parse_size(argv[1], &n) != 0) || n == 0 || n > MAX_N) {
        if (rank == 0)
            fprintf(stderr, "usage: %s [N 1..%zu]\n", argv[0], MAX_N);
        MPI_Finalize();
        return 2;
    }

    int b0 = first_block(rank, nranks), b1 = first_block(rank + 1, nranks);
    size_t lo = block_start((size_t)b0, n), local_n = block_start((size_t)b1, n) - lo;
    double *x = alloc_or_abort(local_n * sizeof *x);

    MPI_Datatype dd_type;
    MPI_Op dd_op;
    MPI_Type_contiguous(2, MPI_DOUBLE, &dd_type);
    MPI_Type_commit(&dd_type);
    MPI_Op_create(dd_sum_op, 1, &dd_op);
    /* The operation itself: every element, and no correction lost. */
    dd in[2] = {{1e100, 0.0}, {1.0, 0.0}}, inout[2] = {{1.0, 0.0}, {1e100, 0.0}};
    MPI_Reduce_local(in, inout, 2, dd_type, dd_op);
    int op_ok = inout[0].hi == 1e100 && inout[0].lo == 1.0 && inout[1].hi == 1e100 &&
                inout[1].lo == 1.0;

    for (size_t i = 0; i < local_n; i++)
        x[i] = leblanc(lo + i, n);
    sums easy = all_sums(x, n, rank, nranks, dd_type, dd_op);
    for (size_t i = 0; i < local_n; i++)
        x[i] = cancelling(lo + i, n);
    sums hard = all_sums(x, n, rank, nranks, dd_type, dd_op);

    int fail = 0;
    if (rank == 0) {
#ifdef SUM_BREAK
        easy.blocks.hi *= 1.0 + 0x1p-50; /* test-only broken build */
#endif
        if (!op_ok) {
            fprintf(stderr, "FAIL: the MPI operation loses a correction or an element\n");
            fail = 1;
        }
        dd exact = leblanc_exact(n);
        double ep = rel_error(easy.plain, exact), ed = rel_error(easy.reduced.hi, exact);
        double eb = rel_error(easy.blocks.hi, exact);
        printf("ranks %d, n %zu\n", nranks, n);
        printf("MPI_SUM      error %9.2e  bits %a\n", ep, easy.plain);
        printf("dd reduce    error %9.2e  bits %a\n", ed, easy.reduced.hi);
        printf("fixed blocks error %9.2e  bits %a\n", eb, easy.blocks.hi);
        printf("cancelling, dd reduce    bits %a\n", hard.reduced.hi);
        printf("cancelling, fixed blocks bits %a\n", hard.blocks.hi);
        const double u = 0x1p-53;
        if (!(fabs(ep) <= (double)n * u) || !(fabs(ed) <= 2.0 * u) || !(fabs(eb) <= 2.0 * u)) {
            fprintf(stderr, "FAIL: error above the limit\n");
            fail = 1;
        }
    }
    MPI_Bcast(&fail, 1, MPI_INT, 0, MPI_COMM_WORLD);

    free(x);
    MPI_Op_free(&dd_op);
    MPI_Type_free(&dd_type);
    MPI_Finalize();
    return fail;
}
