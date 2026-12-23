/* Test tool: an MPI_Cart_create that reverses the ranks, as reorder = 1 allows. Most libraries do
 * not reorder on one node, so code that keeps its MPI_COMM_WORLD rank would pass there. */
#include <mpi.h>

int MPI_Cart_create(MPI_Comm comm, int ndims, const int dims[], const int periods[], int reorder,
                    MPI_Comm *cart)
{
    int rank, size;
    PMPI_Comm_rank(comm, &rank);
    PMPI_Comm_size(comm, &size);
    if (!reorder)
        return PMPI_Cart_create(comm, ndims, dims, periods, 0, cart);
    MPI_Comm reversed;
    PMPI_Comm_split(comm, 0, size - rank, &reversed);
    int rc = PMPI_Cart_create(reversed, ndims, dims, periods, 0, cart);
    PMPI_Comm_free(&reversed);
    return rc;
}
