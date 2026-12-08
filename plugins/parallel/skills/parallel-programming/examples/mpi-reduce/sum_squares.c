/* Sum of i*i for i = 1..n over MPI ranks.
 * - 64-bit accumulation: the sum for n = 100000 is 333338333350000, far beyond INT_MAX.
 * - The MPI datatype matches the C type (int64_t <-> MPI_INT64_T).
 * - Block split that covers 1..n exactly once for any rank count.
 * - Timing: every rank times itself; MIN, MAX and mean show the load imbalance. */
#include <inttypes.h>
#include <mpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define N_MAX 2000000 /* keeps n(n+1)/2 * (2n+1) below INT64_MAX */

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);
    int rank, nprocs;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocs);

    int64_t n = 100000;
    if (argc > 1) {
        char *end;
        long long v = strtoll(argv[1], &end, 10);
        if (*argv[1] == '\0' || *end != '\0' || v < 1 || v > N_MAX) {
            if (rank == 0) fprintf(stderr, "usage: %s [n], 1 <= n <= %d\n", argv[0], N_MAX);
            MPI_Finalize();
            return 2;
        }
        n = v;
    }

    /* The first (n % nprocs) ranks get one extra element. */
    int64_t base = n / nprocs, rem = n % nprocs;
    int64_t count = base + (rank < rem);
    int64_t first = 1 + rank * base + (rank < rem ? rank : rem);

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();
    int64_t local = 0;
    for (int64_t i = first; i < first + count; i++) local += i * i;
    double t = MPI_Wtime() - t0;

    int64_t total = 0;
    MPI_Reduce(&local, &total, 1, MPI_INT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
    double tmin, tmax, tsum;
    MPI_Reduce(&t, &tmin, 1, MPI_DOUBLE, MPI_MIN, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t, &tmax, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t, &tsum, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

    int status = 0;
    if (rank == 0) {
        int64_t expected = n * (n + 1) / 2 * (2 * n + 1) / 3;
        printf("n %" PRId64 "  ranks %d  sum %" PRId64 "\n", n, nprocs, total);
        printf("time min %.3e s  max %.3e s  mean %.3e s\n", tmin, tmax, tsum / nprocs);
        if (total != expected) {
            fprintf(stderr, "wrong sum, expected %" PRId64 "\n", expected);
            status = 1;
        }
        double tmean = tsum / nprocs;
        if (!(tmin <= tmean && tmean <= tmax)) {
            fprintf(stderr, "inconsistent timing reduction\n");
            status = 1;
        }
    }
    MPI_Bcast(&status, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Finalize();
    return status;
}
