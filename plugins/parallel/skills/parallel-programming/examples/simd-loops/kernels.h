/* The same kernels are compiled twice: kernels.c with SCALAR defined and vectorization off, and
 * without it as the vector build. The scalar build is the reference. */
#ifndef KERNELS_H
#define KERNELS_H

#ifndef REAL_CELL /* a test build overrides it to break the mask */
#define REAL_CELL 1
#endif
#define NO_LIMIT 1.0e20

#define TIMESTEP_ARGS                                                                              \
    int n, double g, double sigma, const int *restrict type, const double *restrict H,             \
        const double *restrict U, const double *restrict V, const double *restrict dx,             \
        const double *restrict dy

typedef double timestep_fn(TIMESTEP_ARGS);
typedef double mass_fn(int n, const int *restrict type, const double *restrict H,
                       const double *restrict dx, const double *restrict dy);

timestep_fn timestep_reduction_scalar, timestep_reduction_vector;
timestep_fn timestep_blocked_scalar, timestep_blocked_vector;
mass_fn mass_sum_scalar, mass_sum_vector;

#endif
