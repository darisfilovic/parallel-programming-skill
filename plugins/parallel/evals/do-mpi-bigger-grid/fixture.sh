#!/usr/bin/env bash
set -euo pipefail
cat > halo.c <<'E'
#include <mpi.h>
#include <stdio.h>

#define N 100

int main(int argc, char **argv)
{
    int rank, size;
    double left[N], right[N], from_left[N], from_right[N];

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    int prev = (rank + size - 1) % size, next = (rank + 1) % size;

    for (int i = 0; i < N; i++) {
        left[i] = rank;
        right[i] = rank + 0.5;
    }

    double start = MPI_Wtime();
    MPI_Send(right, N, MPI_DOUBLE, next, 0, MPI_COMM_WORLD);
    MPI_Send(left, N, MPI_DOUBLE, prev, 1, MPI_COMM_WORLD);
    MPI_Recv(from_left, N, MPI_DOUBLE, prev, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    MPI_Recv(from_right, N, MPI_DOUBLE, next, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    double seconds = MPI_Wtime() - start;

    if (rank == 0)
        printf("from left %.1f, from right %.1f, time %.3e s\n", from_left[0], from_right[0], seconds);
    MPI_Finalize();
    return 0;
}
E
printf 'halo: halo.c\n\tmpicc -O2 -Wall -o $@ $<\n' > Makefile
