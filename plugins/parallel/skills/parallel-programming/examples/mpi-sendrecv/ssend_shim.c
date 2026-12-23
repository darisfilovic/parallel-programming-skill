/* Test tool: link this file into any MPI program to replace MPI_Send with MPI_Ssend, through the
 * profiling interface (PMPI). A synchronous send never completes before its receive has started, so
 * code that relies on buffering hangs already with tiny messages. Run the tests under a timeout.
 * It covers C calls of MPI_Send only: not Isend, not the large-count MPI_Send_c, and Fortran only
 * if the library's Fortran interface calls the C one. */
#include <mpi.h>

int MPI_Send(const void *buf, int count, MPI_Datatype type, int dest, int tag, MPI_Comm comm)
{
    return PMPI_Ssend(buf, count, type, dest, tag, comm);
}
