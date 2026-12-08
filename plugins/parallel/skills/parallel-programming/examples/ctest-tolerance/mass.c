/* Total "mass" of a 1D mesh, summed over MPI ranks. A different rank count adds the
 * terms in a different order, so the last digits of the result change: the tests compare
 * against a reference with a tolerance instead of an exact text match. */
#include <math.h>
#include <mpi.h>
#include <stdio.h>

#define NCELLS 1000000L

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);
    int rank, nprocs;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocs);

    long base = NCELLS / nprocs, rem = NCELLS % nprocs;
    long count = base + (rank < rem);
    long first = rank * base + (rank < rem ? rank : rem);

    double local = 0.0;
    for (long i = first; i < first + count; i++) {
        double x = (double)i / NCELLS;
        local += (1.0 + 0.5 * sin(40.0 * x)) / sqrt((double)i + 1.0); /* density * volume */
    }
    double total = 0.0;
    MPI_Reduce(&local, &total, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0) printf("total mass %.15e\n", total);
    MPI_Finalize();
    return 0;
}
