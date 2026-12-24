/* Collective write and read of a 2D block-distributed array with ghost cells, checked against the
 * global index. File layout: one 64-bit header value (columns), then the array in row-major order.
 * Usage: block ROWS COLS FILE */
#include <errno.h>
#include <limits.h>
#include <mpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { HALO = 2 };

/* Files return errors by default instead of aborting, so every call must be checked. */
static void check(int rc, const char *what)
{
    if (rc == MPI_SUCCESS)
        return;
    char text[MPI_MAX_ERROR_STRING];
    int length;
    MPI_Error_string(rc, text, &length);
    fprintf(stderr, "FAIL: %s: %s\n", what, text);
    MPI_Abort(MPI_COMM_WORLD, 1);
}

static int parse(const char *s)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    return errno || end == s || *end || v < 1 || v > INT_MAX / 2 ? 0 : (int)v;
}

/* Part `i` of `parts` of n items: sizes differ by at most one. */
static void split(int n, int parts, int i, int *start, int *count)
{
    int base = n / parts, rest = n % parts;
    *count = base + (i < rest);
    *start = i * base + (i < rest ? i : rest);
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    int dims[2] = {0, 0}, periods[2] = {0, 0}, at[2];
    int global[2] = {argc == 4 ? parse(argv[1]) : 0, argc == 4 ? parse(argv[2]) : 0};
    MPI_Dims_create(size, 2, dims);
    if (!global[0] || !global[1] || dims[0] > global[0] || dims[1] > global[1]) {
        if (rank == 0)
            fprintf(stderr, "usage: block ROWS COLS FILE (at least one row and column per rank)\n");
        MPI_Finalize();
        return 2;
    }
    MPI_Comm grid;
    MPI_Cart_create(MPI_COMM_WORLD, 2, dims, periods, 0, &grid);
    MPI_Cart_coords(grid, rank, 2, at);

    int start[2], count[2], local[2], inner[2] = {HALO, HALO};
    for (int d = 0; d < 2; d++) {
        split(global[d], dims[d], at[d], &start[d], &count[d]);
        local[d] = count[d] + 2 * HALO;
    }
    size_t cells = (size_t)local[0] * (size_t)local[1];
    double *a = malloc(cells * sizeof *a), *b = malloc(cells * sizeof *b);
    if (!a || !b) {
        fprintf(stderr, "FAIL: out of memory\n");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    for (size_t k = 0; k < cells; k++)
        a[k] = b[k] = -1.0; /* ghost cells must never reach the file */
    for (int i = 0; i < count[0]; i++)
        for (int j = 0; j < count[1]; j++)
            a[(size_t)(i + HALO) * (size_t)local[1] + (size_t)(j + HALO)] =
                (double)(start[0] + i) * global[1] + (start[1] + j);

    MPI_Datatype memory, file_part;
    MPI_Type_create_subarray(2, local, count, inner, MPI_ORDER_C, MPI_DOUBLE, &memory);
    MPI_Type_create_subarray(2, global, count, start, MPI_ORDER_C, MPI_DOUBLE, &file_part);
    MPI_Type_commit(&memory);
    MPI_Type_commit(&file_part);

    /* Offsets and sizes are bytes in MPI_Offset, not elements in int. */
    MPI_Offset header = sizeof(int64_t);
#ifdef IO_BREAK
    header = 0; /* forgotten offset: the array overwrites the header */
#endif
    MPI_Offset bytes = header + (MPI_Offset)global[0] * global[1] * (MPI_Offset)sizeof(double);
    int64_t columns = global[1], columns_read = 0;
    MPI_File f;
    check(MPI_File_open(grid, argv[3], MPI_MODE_CREATE | MPI_MODE_RDWR, MPI_INFO_NULL, &f), "open");
    check(MPI_File_set_size(f, bytes), "set size"); /* also cuts off an older, longer file */
    if (rank == 0)
        check(MPI_File_write_at(f, 0, &columns, 1, MPI_INT64_T, MPI_STATUS_IGNORE), "write header");
    check(MPI_File_set_view(f, header, MPI_DOUBLE, file_part, "native", MPI_INFO_NULL), "view");
    check(MPI_File_write_at_all(f, 0, a, 1, memory, MPI_STATUS_IGNORE), "write");
    check(MPI_File_close(&f), "close"); /* a full disk may be reported only here */

    check(MPI_File_open(grid, argv[3], MPI_MODE_RDONLY, MPI_INFO_NULL, &f), "open to read");
    check(MPI_File_read_at_all(f, 0, &columns_read, 1, MPI_INT64_T, MPI_STATUS_IGNORE), "header");
    check(MPI_File_set_view(f, header, MPI_DOUBLE, file_part, "native", MPI_INFO_NULL), "view");
    MPI_Status status;
    int blocks;
    check(MPI_File_read_at_all(f, 0, b, 1, memory, &status), "read");
    MPI_Get_count(&status, memory, &blocks); /* a short read is not an error, but gives no 1 here */
    check(MPI_File_close(&f), "close");

    int bad = columns_read != columns || blocks != 1, any;
    for (size_t k = 0; k < cells; k++)
        bad |= a[k] != b[k];
    MPI_Allreduce(&bad, &any, 1, MPI_INT, MPI_LOR, grid);
    if (rank == 0) {
        if (any)
            fprintf(stderr, "FAIL: the file does not hold what was written\n");
        else
            printf("ok: %d x %d, %d x %d ranks, %lld bytes\n", global[0], global[1], dims[0], dims[1],
                   (long long)bytes);
    }
    MPI_Type_free(&memory);
    MPI_Type_free(&file_part);
    MPI_Comm_free(&grid);
    free(a);
    free(b);
    MPI_Finalize();
    return any ? 1 : 0;
}
