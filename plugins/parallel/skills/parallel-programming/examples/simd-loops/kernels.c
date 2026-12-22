/* Two loops with a condition, after the time step and mass sum examples in Robey and Zamora,
 * chapter 6 (see NOTICE).
 *
 * The square root and the divisions are guarded by an if. A vector version computes them for
 * every lane and masks the unwanted results, which can raise floating-point flags or set errno
 * for cells that the scalar code skips. gcc does this only with both -fno-math-errno and
 * -fno-trapping-math. Without them it still reports "loop vectorized" but runs the sqrt and the
 * divisions one by one. Neither flag assumes that NaN does not occur. */
#include "kernels.h"

#include <math.h>

#ifdef SCALAR
#define NAME(f) f##_scalar
#else
#define NAME(f) f##_vector
#endif

static inline double cell_dt(double g, double sigma, double h, double u, double v, double dx,
                             double dy)
{
    double wave = sqrt(g * h);
    return sigma / ((fabs(u) + wave) / dx + (fabs(v) + wave) / dy);
}

/* The direct form. gcc vectorizes it. clang does not: it accepts a floating-point minimum as a
 * reduction only with -ffinite-math-only and -fno-signed-zeros, and the first breaks isnan(). */
double NAME(timestep_reduction)(TIMESTEP_ARGS)
{
    double mindt = NO_LIMIT;
#pragma omp simd reduction(min : mindt)
    for (int i = 0; i < n; i++) {
        if (type[i] == REAL_CELL) {
            double dt = cell_dt(g, sigma, H[i], U[i], V[i], dx[i], dy[i]);
            if (dt < mindt)
                mindt = dt;
        }
    }
    return mindt;
}

/* The same result with the expensive part in its own loop. Both compilers vectorize that loop,
 * and the cheap minimum may stay scalar. All arrays are read for every i < n. */
double NAME(timestep_blocked)(TIMESTEP_ARGS)
{
    enum { BLOCK = 256 };
    double cand[BLOCK], mindt = NO_LIMIT;
    for (int start = 0; start < n; start += BLOCK) {
        int len = n - start < BLOCK ? n - start : BLOCK;
#pragma omp simd
        for (int k = 0; k < len; k++) {
            int i = start + k;
            double dt = cell_dt(g, sigma, H[i], U[i], V[i], dx[i], dy[i]);
            cand[k] = type[i] == REAL_CELL ? dt : NO_LIMIT;
        }
        for (int k = 0; k < len; k++)
            if (cand[k] < mindt) /* false for NaN: a bad cell is skipped, as in the scalar loop */
                mindt = cand[k];
    }
    return mindt;
}

/* The reduction clause permits the reordering, so no fast-math flag is needed. The last digits
 * differ from the scalar sum. */
double NAME(mass_sum)(int n, const int *restrict type, const double *restrict H,
                      const double *restrict dx, const double *restrict dy)
{
    double sum = 0.0;
#pragma omp simd reduction(+ : sum)
    for (int i = 0; i < n; i++)
        if (type[i] == REAL_CELL)
            sum += H[i] * dx[i] * dy[i];
    return sum;
}
