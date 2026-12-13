/* Adapted from malloc2D.c in the book's Chapter 4 code (Apache-2.0, see NOTICE). */
#include "malloc2d.h"

#include <stdint.h>
#include <stdlib.h>

/* Bytes for the row-pointer table, rounded up so the data block starts on MALLOC2D_ALIGN.
 * Returns 0 on overflow. */
static size_t header_bytes(size_t rows)
{
    if (rows > (SIZE_MAX - (MALLOC2D_ALIGN - 1)) / sizeof(double *))
        return 0;
    size_t bytes = rows * sizeof(double *);
    return (bytes + MALLOC2D_ALIGN - 1) / MALLOC2D_ALIGN * MALLOC2D_ALIGN;
}

/* One aligned block of header + count doubles, total rounded up to the alignment as
 * aligned_alloc requires. Returns NULL on overflow or allocation failure. */
static double **alloc_block(size_t rows, size_t count, double **data)
{
    size_t header = header_bytes(rows);
    if (header == 0 || count > (SIZE_MAX - header - (MALLOC2D_ALIGN - 1)) / sizeof(double))
        return NULL;
    size_t total = header + count * sizeof(double);
    total = (total + MALLOC2D_ALIGN - 1) / MALLOC2D_ALIGN * MALLOC2D_ALIGN;
    double **x = aligned_alloc(MALLOC2D_ALIGN, total);
    if (x == NULL)
        return NULL;
    *data = (double *)((char *)x + header);
    return x;
}

double **malloc2d(size_t jmax, size_t imax)
{
    if (jmax == 0 || imax == 0 || imax > SIZE_MAX / jmax)
        return NULL;
    double *data;
    double **x = alloc_block(jmax, jmax * imax, &data);
    if (x == NULL)
        return NULL;
    for (size_t j = 0; j < jmax; j++) {
#ifdef MALLOC2D_BREAK_ROWS
        /* Test-only broken layout: rows overlap the next one. Never define this in real use. */
        x[j] = data + j * (imax - 1);
#else
        x[j] = data + j * imax;
#endif
    }
    return x;
}

double **malloc2d_lower(size_t n)
{
    /* n(n+1)/2 without overflow: halve the even factor first. */
    if (n == 0 || n == SIZE_MAX)
        return NULL;
    size_t a = n, b = n + 1;
    if (a % 2 == 0)
        a /= 2;
    else
        b /= 2;
    if (a > SIZE_MAX / b)
        return NULL;
    double *data;
    double **x = alloc_block(n, a * b, &data);
    if (x == NULL)
        return NULL;
    size_t start = 0;
    for (size_t j = 0; j < n; j++) {
        x[j] = data + start;
        start += j + 1;
    }
    return x;
}
