/* Hybrid MPI and OpenMP 5-point stencil, rows split over the ranks. Only the main thread calls MPI,
 * outside parallel regions, so MPI_THREAD_FUNNELED is enough. The threads update the rows that need
 * no ghost data while the messages travel. The result is compared bit for bit with a serial run.
 *
 * Usage: mpiexec -n P hybrid NY NX ITERATIONS
 * Exit 0 ok, 1 differs from serial, 2 usage (also NY < P), 4 thread level too low. */
#include <errno.h>
#include <mpi.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Row j of an array with nx + 2 columns. Rows 0 and ny + 1 are ghost or boundary rows. */
#define ROW(a, j) ((a) + (size_t)(j) * ((size_t)nx + 2))

static double *alloc_grid(int ny, int nx)
{
    double *a = calloc(((size_t)ny + 2) * ((size_t)nx + 2), sizeof *a);
    if (a == NULL) {
        fprintf(stderr, "allocation failed\n");
        MPI_Abort(MPI_COMM_WORLD, 3);
    }
    return a;
}

static double start_value(int j, int i)
{
    return (double)((j * 31 + i * 17) % 101) / 7.0;
}

static int team; /* threads that really ran the last update, not the number asked for */

/* Rows j0 to j1 (inclusive); an empty range is fine. */
static void update(const double *restrict x, double *restrict xnew, int nx, int j0, int j1)
{
#pragma omp parallel for default(none) shared(x, xnew, nx, j0, j1, team) schedule(static)
    for (int j = j0; j <= j1; j++) {
        if (j == j0)
            team = omp_get_num_threads();
        const double *c = ROW(x, j), *s = ROW(x, j - 1), *n = ROW(x, j + 1);
        double *out = ROW(xnew, j);
#pragma omp simd
        for (int i = 1; i <= nx; i++)
            out[i] = (c[i] + c[i - 1] + c[i + 1] + s[i] + n[i]) / 5.0;
    }
}

static double *run(double *x, double *xnew, int ny, int nx, int iters, int lo, int hi)
{
    for (int it = 0; it < iters; it++) {
        MPI_Request r[4];
        MPI_Irecv(ROW(x, 0) + 1, nx, MPI_DOUBLE, lo, 1, MPI_COMM_WORLD, &r[0]);
        MPI_Irecv(ROW(x, ny + 1) + 1, nx, MPI_DOUBLE, hi, 0, MPI_COMM_WORLD, &r[1]);
        MPI_Isend(ROW(x, 1) + 1, nx, MPI_DOUBLE, lo, 0, MPI_COMM_WORLD, &r[2]);
        MPI_Isend(ROW(x, ny) + 1, nx, MPI_DOUBLE, hi, 1, MPI_COMM_WORLD, &r[3]);
        update(x, xnew, nx, 2, ny - 1); /* reads no ghost row; reading a send buffer is allowed */
        MPI_Waitall(4, r, MPI_STATUSES_IGNORE);
#ifdef HYBRID_BREAK
        if (it > 0) /* test-only: as if the first row had used the ghost row before the wait */
            memset(ROW(x, 0), 0, ((size_t)nx + 2) * sizeof *x);
#endif
        update(x, xnew, nx, 1, 1);
        if (ny > 1)
            update(x, xnew, nx, ny, ny);
        double *t = x;
        x = xnew;
        xnew = t;
    }
    return x;
}

static int parse_int(const char *s, int max, int *out)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < 1 || v > max)
        return -1;
    *out = (int)v;
    return 0;
}

int main(int argc, char *argv[])
{
    int provided;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
#ifdef HYBRID_NO_THREADS
    provided = MPI_THREAD_SINGLE; /* test-only */
#endif
#ifdef HYBRID_MULTIPLE
    provided = MPI_THREAD_MULTIPLE; /* test-only: more than asked is fine */
#endif
    int rank, nranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);
    /* The levels are ordered and a library may return a higher one: test with <, never with !=. */
    if (provided < MPI_THREAD_FUNNELED) {
        fprintf(stderr, "MPI does not support MPI_THREAD_FUNNELED\n");
        MPI_Abort(MPI_COMM_WORLD, 4);
    }

    int gny = 0, nx = 0, iters = 0;
    if (argc != 4 || parse_int(argv[1], 10000, &gny) != 0 || parse_int(argv[2], 10000, &nx) != 0 ||
        parse_int(argv[3], 100000, &iters) != 0 || gny < nranks) {
        if (rank == 0)
            fprintf(stderr, "usage: %s NY(ranks..10000) NX(1..10000) ITERATIONS(1..100000)\n",
                    argv[0]);
        MPI_Finalize();
        return 2;
    }

    int first = (int)((long)gny * rank / nranks);
    int ny = (int)((long)gny * (rank + 1) / nranks) - first;
    int lo = rank > 0 ? rank - 1 : MPI_PROC_NULL, hi = rank < nranks - 1 ? rank + 1 : MPI_PROC_NULL;
    double *a = alloc_grid(ny, nx), *b = alloc_grid(ny, nx);
#pragma omp parallel for default(none) shared(a, ny, nx, first) schedule(static)
    for (int j = 1; j <= ny; j++)
        for (int i = 1; i <= nx; i++)
            ROW(a, j)[i] = start_value(first + j - 1, i - 1);
    MPI_Barrier(MPI_COMM_WORLD);
    double t = MPI_Wtime();
    double *x = run(a, b, ny, nx, iters, lo, hi);
    t = MPI_Wtime() - t;

    /* Collect whole rows, so counts are in rows and stay small. */
    MPI_Datatype row;
    MPI_Type_contiguous(nx + 2, MPI_DOUBLE, &row);
    MPI_Type_commit(&row);
    int *counts = NULL, *displs = NULL;
    double *all = NULL;
    if (rank == 0) {
        counts = malloc((size_t)nranks * sizeof *counts);
        displs = malloc((size_t)nranks * sizeof *displs);
        if (counts == NULL || displs == NULL) {
            fprintf(stderr, "allocation failed\n");
            MPI_Abort(MPI_COMM_WORLD, 3);
        }
        all = alloc_grid(gny, nx);
        for (int r = 0; r < nranks; r++) {
            displs[r] = (int)((long)gny * r / nranks);
            counts[r] = (int)((long)gny * (r + 1) / nranks) - displs[r];
        }
    }
    MPI_Gatherv(ROW(x, 1), ny, row, rank == 0 ? ROW(all, 1) : NULL, counts, displs, row, 0,
                MPI_COMM_WORLD);
    MPI_Type_free(&row);
    int min_threads;
    double slowest;
    MPI_Reduce(&team, &min_threads, 1, MPI_INT, MPI_MIN, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t, &slowest, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    int bad = 0;
    if (rank == 0) {
        double *sa = alloc_grid(gny, nx), *sb = alloc_grid(gny, nx);
        for (int j = 1; j <= gny; j++)
            for (int i = 1; i <= nx; i++)
                ROW(sa, j)[i] = start_value(j - 1, i - 1);
        /* Written out again on purpose: with update() a wrong formula would match itself. */
        for (int it = 0; it < iters; it++) {
            for (int j = 1; j <= gny; j++)
                for (int i = 1; i <= nx; i++)
                    ROW(sb, j)[i] = (ROW(sa, j)[i] + ROW(sa, j)[i - 1] + ROW(sa, j)[i + 1] +
                                     ROW(sa, j - 1)[i] + ROW(sa, j + 1)[i]) / 5.0;
            double *swap = sa;
            sa = sb;
            sb = swap;
        }
        const double *ref = sa;
        for (int j = 1; j <= gny; j++)
            bad |= memcmp(ROW(ref, j) + 1, ROW(all, j) + 1, (size_t)nx * sizeof *ref) != 0;
        free(sa);
        free(sb);
        if (bad)
            fprintf(stderr, "FAIL: differs from the serial result\n");
        else
            printf("ok: %d ranks, %d threads, slowest rank %.3f ms\n", nranks, min_threads,
                   slowest * 1e3);
    }
    MPI_Bcast(&bad, 1, MPI_INT, 0, MPI_COMM_WORLD);
    free(a);
    free(b);
    free(all);
    free(counts);
    free(displs);
    MPI_Finalize();
    return bad;
}
