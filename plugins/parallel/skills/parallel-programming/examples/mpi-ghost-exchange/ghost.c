/* Ghost cell exchange on a 2D or 3D process grid, for any halo width, with subarray datatypes:
 *   phased     one dimension after the other; each phase also sends the ghost cells filled by the
 *              earlier ones, so edges and corners arrive without messages to diagonal neighbors
 *   neighbor   all faces in one MPI_Neighbor_alltoallw; ghost cells on edges and corners stay stale
 * Every real cell holds its global index, so each ghost cell has one correct value and the test
 * checks all of them, also those that must not change.
 *
 * All types describe the whole local array and carry their own start, so every call gets the same
 * buffer address and there is no pointer or byte offset to get wrong.
 *
 * Usage: mpiexec -n P ghost HALO PERIODIC(0|1) NZ NY [NX]
 * Exit 0 ok, 1 wrong ghost cells, 2 usage, also when a rank would have fewer cells than HALO. */
#include <errno.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

#define MAXD 3
enum { SEND_LO, SEND_HI, RECV_LO, RECV_HI, NTYPES };

typedef struct {
    int ndims, halo, periodic, rank;
    int global[MAXD]; /* cells of the whole mesh */
    int first[MAXD];  /* global index of the first real cell */
    int n[MAXD];      /* real cells of this rank */
    int full[MAXD];   /* n + 2 * halo */
    int lo[MAXD], hi[MAXD];
    MPI_Comm comm;
} grid;

/* The four slabs of dimension d. With corners, the dimensions after d (exchanged earlier) are
 * taken in full, ghost cells included; the others only with their real cells. */
static void make_types(const grid *g, int d, int corners, MPI_Datatype t[NTYPES])
{
    int size[MAXD], start[MAXD];
    for (int k = 0; k < g->ndims; k++) {
        int whole = corners && k > d;
        size[k] = whole ? g->full[k] : g->n[k];
        start[k] = whole ? 0 : g->halo;
    }
    size[d] = g->halo;
    int at[NTYPES];
    at[SEND_LO] = g->halo;           /* first real cells */
    at[SEND_HI] = g->n[d];           /* last halo real cells: halo + n - halo */
    at[RECV_LO] = 0;
    at[RECV_HI] = g->halo + g->n[d]; /* behind the last real cell */
#ifdef GHOST_BREAK
    at[SEND_HI] = g->halo + g->n[d] - 1; /* test-only: right for a halo of 1, wrong for 2 */
#endif
    for (int i = 0; i < NTYPES; i++) {
        start[d] = at[i];
        MPI_Type_create_subarray(g->ndims, g->full, size, start, MPI_ORDER_C, MPI_DOUBLE, &t[i]);
        MPI_Type_commit(&t[i]);
    }
}

static void free_types(MPI_Datatype t[NTYPES])
{
    for (int i = 0; i < NTYPES; i++)
        MPI_Type_free(&t[i]);
}

/* The tag names the direction of travel. It matters when lo and hi are the same rank (a periodic
 * dimension with one or two ranks). */
static void exchange_phased(const grid *g, double *x)
{
#ifdef GHOST_NO_PHASES
    MPI_Request all[4 * MAXD]; /* test-only: all dimensions at once, so corners are stale */
#endif
    for (int d = g->ndims - 1; d >= 0; d--) {
        MPI_Datatype t[NTYPES];
        make_types(g, d, 1, t); /* a real code creates them once, before the time loop */
        MPI_Request local[4], *r = local;
#ifdef GHOST_NO_PHASES
        r = &all[4 * d];
        (void)local;
#endif
        MPI_Irecv(x, 1, t[RECV_HI], g->hi[d], 0, g->comm, &r[0]);
        MPI_Irecv(x, 1, t[RECV_LO], g->lo[d], 1, g->comm, &r[1]);
        MPI_Isend(x, 1, t[SEND_LO], g->lo[d], 0, g->comm, &r[2]);
        MPI_Isend(x, 1, t[SEND_HI], g->hi[d], 1, g->comm, &r[3]);
#ifndef GHOST_NO_PHASES
        MPI_Waitall(4, r, MPI_STATUSES_IGNORE); /* the next phase sends these ghost cells */
#endif
        free_types(t); /* legal: a pending operation keeps its type alive */
    }
#ifdef GHOST_NO_PHASES
    MPI_Waitall(4 * g->ndims, all, MPI_STATUSES_IGNORE);
#endif
}

/* Neighbor order on a Cartesian communicator: per dimension, the lower one, then the upper. */
static void exchange_neighbor(const grid *g, double *x)
{
    MPI_Datatype t[MAXD][NTYPES], send[2 * MAXD], recv[2 * MAXD];
    int counts[2 * MAXD];
    MPI_Aint displs[2 * MAXD]; /* bytes; all 0, because the types carry the start */
    for (int d = 0; d < g->ndims; d++) {
        make_types(g, d, 0, t[d]);
        send[2 * d] = t[d][SEND_LO];
        send[2 * d + 1] = t[d][SEND_HI];
        recv[2 * d] = t[d][RECV_LO];
        recv[2 * d + 1] = t[d][RECV_HI];
        for (int s = 0; s < 2; s++) {
            counts[2 * d + s] = 1;
            displs[2 * d + s] = 0;
        }
    }
    /* In place in the same array: allowed, because no cell is both sent and received. */
    MPI_Neighbor_alltoallw(x, counts, displs, send, x, counts, displs, recv, g->comm);
    for (int d = 0; d < g->ndims; d++)
        free_types(t[d]);
}

static size_t local_cells(const grid *g)
{
    size_t cells = 1;
    for (int d = 0; d < g->ndims; d++)
        cells *= (size_t)g->full[d];
    return cells;
}

/* What local cell c must hold after an exchange: the global index of the cell it mirrors, or -1 if
 * it lies outside the mesh. Without corners, edge and corner ghost cells keep a value that differs
 * between ranks, so that a stale cell sent by mistake is visible too. */
static double expected(const grid *g, size_t c, int corners, int *ghost_dims)
{
    int idx[MAXD], outside = 0;
    for (int d = g->ndims - 1; d >= 0; d--) {
        idx[d] = (int)(c % (size_t)g->full[d]) - g->halo;
        c /= (size_t)g->full[d];
    }
    double value = 0.0;
    *ghost_dims = 0;
    for (int d = 0; d < g->ndims; d++) {
        *ghost_dims += idx[d] < 0 || idx[d] >= g->n[d];
        int at = g->first[d] + idx[d];
        if (at < 0 || at >= g->global[d]) {
            outside |= !g->periodic;
            at = (at + g->global[d]) % g->global[d];
        }
        value = value * g->global[d] + at;
    }
    if (*ghost_dims > 1 && !corners)
        return -2.0 - g->rank;
    return outside ? -1.0 : value;
}

static long wrong_cells(const grid *g, double *x, int corners)
{
    size_t cells = local_cells(g);
    int ghost_dims;
    for (size_t c = 0; c < cells; c++) {
        double v = expected(g, c, corners, &ghost_dims);
        x[c] = ghost_dims == 0 || (ghost_dims > 1 && !corners) ? v : -1.0;
    }
    if (corners)
        exchange_phased(g, x);
    else
        exchange_neighbor(g, x);
    long bad = 0;
    for (size_t c = 0; c < cells; c++)
        bad += x[c] != expected(g, c, corners, &ghost_dims);
    MPI_Allreduce(MPI_IN_PLACE, &bad, 1, MPI_LONG, MPI_SUM, g->comm);
    return bad;
}

static int parse_int(const char *s, int min, int max, int *out)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < min || v > max)
        return -1;
    *out = (int)v;
    return 0;
}

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int rank, nranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    grid g = {.ndims = argc - 3};
    int ok = (g.ndims == 2 || g.ndims == 3) && parse_int(argv[1], 1, 8, &g.halo) == 0 &&
             parse_int(argv[2], 0, 1, &g.periodic) == 0;
    for (int d = 0; ok && d < g.ndims; d++)
        ok = parse_int(argv[3 + d], 1, 512, &g.global[d]) == 0;
    if (!ok) {
        if (rank == 0)
            fprintf(stderr, "usage: %s HALO(1..8) PERIODIC(0|1) NZ NY [NX] (1..512)\n", argv[0]);
        MPI_Finalize();
        return 2;
    }

    /* MPI_Dims_create sees only the number of ranks, not the shape of the mesh. For long, thin
     * meshes choose dims yourself. */
    int dims[MAXD] = {0}, periods[MAXD] = {0}, coords[MAXD] = {0};
    for (int d = 0; d < g.ndims; d++)
        periods[d] = g.periodic;
    MPI_Dims_create(nranks, g.ndims, dims);
    MPI_Cart_create(MPI_COMM_WORLD, g.ndims, dims, periods, 1, &g.comm);
    MPI_Comm_rank(g.comm, &rank); /* reorder = 1: the rank may differ from MPI_COMM_WORLD */
    MPI_Cart_coords(g.comm, rank, g.ndims, coords);
    g.rank = rank;

    int fits = 1;
    for (int d = 0; d < g.ndims; d++) {
        g.first[d] = (int)((long)g.global[d] * coords[d] / dims[d]);
        g.n[d] = (int)((long)g.global[d] * (coords[d] + 1) / dims[d]) - g.first[d];
        g.full[d] = g.n[d] + 2 * g.halo;
        MPI_Cart_shift(g.comm, d, 1, &g.lo[d], &g.hi[d]); /* MPI_PROC_NULL at an open border */
        fits &= g.n[d] >= g.halo; /* else ghost cells would come from the neighbor's neighbor */
    }
    MPI_Allreduce(MPI_IN_PLACE, &fits, 1, MPI_INT, MPI_MIN, g.comm);
    if (!fits) {
        if (rank == 0)
            fprintf(stderr, "a rank would own fewer cells than the halo is wide\n");
        MPI_Comm_free(&g.comm);
        MPI_Finalize();
        return 2;
    }

    double *x = malloc(local_cells(&g) * sizeof *x);
    if (x == NULL) {
        fprintf(stderr, "allocation failed\n");
        MPI_Abort(MPI_COMM_WORLD, 3);
    }
    /* MPICH 4.2.1 swaps the two blocks of a dimension when a periodic grid has one rank. */
    int skip = g.periodic && nranks == 1;
    long phased = wrong_cells(&g, x, 1), neighbor = skip ? 0 : wrong_cells(&g, x, 0);
    free(x);
    if (rank == 0) {
        if (phased != 0)
            fprintf(stderr, "FAIL: phased exchange, %ld wrong cells\n", phased);
        if (neighbor != 0)
            fprintf(stderr, "FAIL: neighbor exchange, %ld wrong cells\n", neighbor);
        if (phased == 0 && neighbor == 0)
            printf("ok: %d ranks, %dD, halo %d, periodic %d, grid %d x %d x %d%s\n", nranks,
                   g.ndims, g.halo, g.periodic, dims[0], dims[1], g.ndims == 3 ? dims[2] : 1,
                   skip ? ", neighbor version skipped" : "");
    }
    MPI_Comm_free(&g.comm);
    MPI_Finalize();
    return phased != 0 || neighbor != 0;
}
