/* Every rank sends n doubles to its right neighbor and receives from the left one, three ways:
 *   sendrecv     MPI_Sendrecv
 *   nonblocking  MPI_Irecv, MPI_Isend, MPI_Waitall
 *   unsafe       MPI_Send, then MPI_Recv: works only while the library buffers the message
 * Link with ssend_shim.c to turn every MPI_Send into MPI_Ssend. The unsafe version then hangs at
 * any size, also with one element, and the correct ones do not.
 *
 * Usage: mpiexec -n P ring sendrecv|nonblocking|unsafe N    Exit 0 ok, 1 wrong data, 2 usage. */
#include <errno.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_N (1L << 26)

static void exchange(const char *how, const double *send, double *recv, int n, int left, int right)
{
    MPI_Comm comm = MPI_COMM_WORLD;
    if (strcmp(how, "sendrecv") == 0) {
        MPI_Sendrecv(send, n, MPI_DOUBLE, right, 0, recv, n, MPI_DOUBLE, left, 0, comm,
                     MPI_STATUS_IGNORE);
    } else if (strcmp(how, "nonblocking") == 0) {
        /* Neither buffer may be touched between these calls and the wait. */
        MPI_Request req[2];
        MPI_Irecv(recv, n, MPI_DOUBLE, left, 0, comm, &req[0]);
        MPI_Isend(send, n, MPI_DOUBLE, right, 0, comm, &req[1]);
        MPI_Waitall(2, req, MPI_STATUSES_IGNORE);
    } else { /* wrong on purpose: all ranks can block in the send */
        MPI_Send(send, n, MPI_DOUBLE, right, 0, comm);
        MPI_Recv(recv, n, MPI_DOUBLE, left, 0, comm, MPI_STATUS_IGNORE);
    }
}

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int rank, nranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    /* Every rank checks the same arguments, so all of them leave the same way. */
    long n = 0;
    int ok = argc == 3 && (strcmp(argv[1], "sendrecv") == 0 ||
                           strcmp(argv[1], "nonblocking") == 0 || strcmp(argv[1], "unsafe") == 0);
    if (ok) {
        char *end;
        errno = 0;
        n = strtol(argv[2], &end, 10);
        ok = errno == 0 && end != argv[2] && *end == '\0' && n >= 1 && n <= MAX_N;
    }
    if (!ok) {
        if (rank == 0)
            fprintf(stderr, "usage: %s sendrecv|nonblocking|unsafe N(1..%ld)\n", argv[0], MAX_N);
        MPI_Finalize();
        return 2;
    }

    double *send = malloc((size_t)n * sizeof *send), *recv = malloc((size_t)n * sizeof *recv);
    if (send == NULL || recv == NULL) {
        fprintf(stderr, "allocation failed\n");
        MPI_Abort(MPI_COMM_WORLD, 3); /* exit() on one rank could leave the others waiting */
    }
    for (long i = 0; i < n; i++) {
        send[i] = (double)rank * 1e9 + (double)i;
        recv[i] = -1.0;
    }
    int left = (rank + nranks - 1) % nranks, right = (rank + 1) % nranks;
#ifdef RING_BREAK
    if (rank == 0)
        send[0] = -5.0; /* test-only: only rank 1 can see it */
#endif
    exchange(argv[1], send, recv, (int)n, left, right);

    int bad = 0, source = (rank + nranks - 1) % nranks; /* not left: that is under test */
    for (long i = 0; i < n; i++)
        bad |= recv[i] != (double)source * 1e9 + (double)i;
    MPI_Allreduce(MPI_IN_PLACE, &bad, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    if (rank == 0 && bad)
        fprintf(stderr, "FAIL: wrong data after %s\n", argv[1]);
    if (rank == 0 && !bad)
        printf("ok: %s, %d ranks, %ld doubles\n", argv[1], nranks, n);
    free(send);
    free(recv);
    MPI_Finalize();
    return bad;
}
