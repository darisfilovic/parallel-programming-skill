/* Contiguous 2D arrays in C: one allocation holds the row pointers and the data.
 *
 * Adapted from malloc2D.c in the book's Chapter 4 code (Apache-2.0, see NOTICE), with size_t
 * sizes, overflow and NULL checks, a 64-byte aligned data block, and a triangular variant. */
#ifndef MALLOC2D_H
#define MALLOC2D_H

#include <stddef.h>

/* Alignment of the data block: one cache line on most x86 and Arm cores. */
#define MALLOC2D_ALIGN 64

/* x[j][i], 0 <= j < jmax, 0 <= i < imax, row major. x[0] is the start of jmax * imax contiguous
 * doubles, so x[0] can go to MPI, fwrite, a GPU copy or Fortran in one call. Returns NULL when
 * a dimension is 0, the size overflows size_t, or the allocation fails. Release with free(x). */
double **malloc2d(size_t jmax, size_t imax);

/* Lower-left triangular n x n matrix: row j holds j + 1 values (x[j][0..j]), n(n+1)/2 doubles
 * in total, contiguous from x[0]. Same NULL rules; release with free(x). */
double **malloc2d_lower(size_t n);

#endif
