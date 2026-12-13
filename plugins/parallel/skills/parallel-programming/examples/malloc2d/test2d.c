/* Checks the contiguous 2D allocators: layout, alignment, one-call I/O, the Fortran view of the
 * same block, the triangular variant, a heap pointer to a variable-length array, and the
 * failure paths. Prints one "ok" line per check; exits 1 on the first failure, 2 on bad usage.
 * Usage: test2d SCRATCH_FILE (a path it may create and removes again). */
#include "malloc2d.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void row_sums(const double *u, int nx, int ny, double *s); /* row_sums.f90 */

static int fail(const char *what)
{
    fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

static int check_layout(void)
{
    const size_t jmax = 5, imax = 7;
    double **x = malloc2d(jmax, imax);
    if (x == NULL)
        return fail("malloc2d(5, 7) returned NULL");
    int rc = 0;
    if ((uintptr_t)x[0] % 64 != 0) /* the literal, so a wrong MALLOC2D_ALIGN is caught */
        rc = fail("data block is not 64-byte aligned");
    for (size_t j = 0; j < jmax && rc == 0; j++) {
        if (x[j] != x[0] + j * imax)
            rc = fail("rows are not contiguous");
        for (size_t i = 0; i < imax; i++)
            x[j][i] = (double)(j * imax + i);
    }
    /* The same memory read as a flat 1D array with a manual index. */
    for (size_t k = 0; k < jmax * imax && rc == 0; k++)
        if (x[0][k] != (double)k)
            rc = fail("1D view differs from 2D view");
    free(x);
    if (rc == 0)
        puts("ok layout: rows contiguous, data 64-byte aligned, 1D and 2D views agree");
    return rc;
}

/* One fwrite and one fread move the whole array: impossible with row-by-row malloc. */
static int check_io(const char *path)
{
    const size_t jmax = 64, imax = 48, n = jmax * imax;
    double **a = malloc2d(jmax, imax), **b = malloc2d(jmax, imax);
    int rc = 0;
    FILE *f = NULL;
    if (a == NULL || b == NULL) {
        rc = fail("malloc2d for the I/O check");
        goto out;
    }
    for (size_t k = 0; k < n; k++)
        a[0][k] = 0.5 * (double)k;
    f = fopen(path, "w+b");
    if (f == NULL) {
        rc = fail("cannot open the scratch file");
        goto out;
    }
    if (fwrite(a[0], sizeof(double), n, f) != n || fflush(f) != 0)
        rc = fail("fwrite of the whole block");
    else if (fseek(f, 0, SEEK_SET) != 0 || fread(b[0], sizeof(double), n, f) != n)
        rc = fail("fread of the whole block");
    else if (memcmp(a[0], b[0], n * sizeof(double)) != 0)
        rc = fail("block read back differs");
    if (fclose(f) != 0 && rc == 0)
        rc = fail("fclose");
    if (remove(path) != 0 && rc == 0)
        rc = fail("remove the scratch file");
out:
    free(a);
    free(b);
    if (rc == 0)
        puts("ok io: whole array written and read back with one fwrite and one fread");
    return rc;
}

/* The Fortran routine sees u(nx, ny) column major; that is the C block u[ny][nx] row major. */
static int check_fortran(void)
{
    const int nx = 6, ny = 4;
    double **u = malloc2d((size_t)ny, (size_t)nx);
    double s[4];
    if (u == NULL)
        return fail("malloc2d for the Fortran check");
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nx; i++)
            u[j][i] = 10.0 * j + i;
    row_sums(u[0], nx, ny, s);
    int rc = 0;
    for (int j = 0; j < ny && rc == 0; j++) {
        double expect = 0.0;
        for (int i = 0; i < nx; i++)
            expect += u[j][i];
        if (s[j] != expect)
            rc = fail("Fortran u(:, j+1) is not C row u[j]");
    }
    free(u);
    if (rc == 0)
        puts("ok fortran: C u[j][i] is Fortran u(i+1, j+1), passed as u[0] without a copy");
    return rc;
}

static int check_lower(void)
{
    const size_t n = 6;
    double **x = malloc2d_lower(n);
    if (x == NULL)
        return fail("malloc2d_lower(6) returned NULL");
    int rc = 0;
    size_t k = 0;
    for (size_t j = 0; j < n; j++)
        for (size_t i = 0; i <= j; i++)
            x[j][i] = (double)k++;
    if (k != n * (n + 1) / 2)
        rc = fail("triangle size");
    for (size_t m = 0; m < k && rc == 0; m++)
        if (x[0][m] != (double)m)
            rc = fail("triangle rows are not contiguous");
    if (rc == 0 && x[n - 1] != x[0] + (n - 1) * n / 2)
        rc = fail("last triangle row starts at the wrong offset");
    free(x);
    if (rc == 0)
        puts("ok lower: 6 rows of 1..6 values, 21 contiguous doubles");
    return rc;
}

/* C99 and later (C23 makes variably modified types mandatory): a heap pointer to a row of nx
 * doubles gives u[j][i] indexing on one contiguous block with no row-pointer table. */
static int check_vla_pointer(void)
{
#ifdef __STDC_NO_VLA__
    puts("ok vla: skipped, this compiler has no variably modified types");
    return 0;
#else
    size_t ny = 3, nx = 5;
    double (*u)[nx] = malloc(sizeof(double[ny][nx]));
    if (u == NULL)
        return fail("malloc for the VLA pointer");
    for (size_t j = 0; j < ny; j++)
        for (size_t i = 0; i < nx; i++)
            u[j][i] = (double)(j * nx + i);
    int rc = 0;
    const double *flat = &u[0][0];
    for (size_t k = 0; k < ny * nx && rc == 0; k++)
        if (flat[k] != (double)k)
            rc = fail("VLA pointer rows are not contiguous");
    free(u);
    if (rc == 0)
        puts("ok vla: double (*u)[nx] = malloc(sizeof(double[ny][nx])) is one block");
    return rc;
#endif
}

/* Every small shape: write every element (ASan and Valgrind catch a block that is too small,
 * which the 64-byte round-up can hide for one shape) and check the alignment each time. */
static int check_all_small_shapes(void)
{
    for (size_t jmax = 1; jmax <= 17; jmax++)
        for (size_t imax = 1; imax <= 9; imax++) {
            double **x = malloc2d(jmax, imax);
            if (x == NULL)
                return fail("malloc2d of a small shape returned NULL");
            int bad = (uintptr_t)x[0] % 64 != 0;
            for (size_t j = 0; j < jmax; j++)
                for (size_t i = 0; i < imax; i++)
                    x[j][i] = (double)(j * imax + i);
            bad |= x[jmax - 1][imax - 1] != (double)(jmax * imax - 1);
            free(x);
            if (bad)
                return fail("a small rectangular shape is misaligned or wrong");
        }
    for (size_t n = 1; n <= 40; n++) {
        double **x = malloc2d_lower(n);
        if (x == NULL)
            return fail("malloc2d_lower of a small size returned NULL");
        int bad = (uintptr_t)x[0] % 64 != 0;
        size_t k = 0;
        for (size_t j = 0; j < n; j++)
            for (size_t i = 0; i <= j; i++)
                x[j][i] = (double)k++;
        bad |= x[n - 1][n - 1] != (double)(n * (n + 1) / 2 - 1);
        free(x);
        if (bad)
            return fail("a small triangle is misaligned or wrong");
    }
    puts("ok shapes: every shape up to 17 x 9 and triangles up to 40 written and aligned");
    return 0;
}

static int check_failures(void)
{
    if (malloc2d(0, 4) != NULL || malloc2d(4, 0) != NULL || malloc2d_lower(0) != NULL)
        return fail("a zero dimension did not return NULL");
    if (malloc2d(SIZE_MAX / 2, 4) != NULL || malloc2d(4, SIZE_MAX / 4) != NULL)
        return fail("an overflowing size did not return NULL");
    /* Products that wrap to a small number: only the imax > SIZE_MAX / jmax check stops them
     * (2 x (SIZE_MAX/2 + 2) wraps to 2 elements). */
    if (malloc2d(2, SIZE_MAX / 2 + 2) != NULL || malloc2d(16, SIZE_MAX / 16 + 2) != NULL)
        return fail("a size that wraps to a small product did not return NULL");
    if (malloc2d_lower(SIZE_MAX) != NULL || malloc2d_lower(SIZE_MAX / 2) != NULL)
        return fail("an overflowing triangle did not return NULL");
    /* 1 PiB fits size_t but exceeds the user address space of current 64-bit systems (128 TiB
     * on x86-64 Linux; tested there only): the allocation must fail cleanly. Stay below 2^63
     * bytes, which Valgrind rejects as a "fishy" size. */
    if (malloc2d((size_t)1 << 30, (size_t)1 << 17) != NULL)
        return fail("an impossible allocation did not return NULL");
    puts("ok failures: zero sizes, overflow and impossible sizes return NULL");
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s SCRATCH_FILE\n", argv[0]);
        return 2;
    }
    if (check_layout() || check_io(argv[1]) || check_fortran() || check_lower() ||
        check_vla_pointer() || check_all_small_shapes() || check_failures())
        return 1;
    return 0;
}
