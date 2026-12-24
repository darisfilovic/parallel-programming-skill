/* A 5-point stencil with OpenMP target offload: one data region, a pointer swap on the device and a
 * reduction. The result is compared with a serial run on the host.
 * Usage: stencil N STEPS [gpu]   ("gpu": fail when the loops did not run on a device) */
#include <errno.h>
#include <math.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long parse(const char *s)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    return errno || end == s || *end || v < 1 || v > 30000 ? 0 : v;
}

static double *serial(size_t n, long steps, double *restrict a, double *restrict b)
{
    for (long s = 0; s < steps; s++) {
        for (size_t j = 1; j < n - 1; j++)
            for (size_t i = 1; i < n - 1; i++)
                b[j * n + i] = 0.25 * (a[(j - 1) * n + i] + a[(j + 1) * n + i] + a[j * n + i - 1] +
                                       a[j * n + i + 1]);
        double *t = a;
        a = b;
        b = t;
    }
    return a;
}

int main(int argc, char **argv)
{
    size_t n = argc >= 3 ? (size_t)parse(argv[1]) : 0;
    long steps = argc >= 3 ? parse(argv[2]) : 0;
    int need_gpu = argc == 4 && strcmp(argv[3], "gpu") == 0;
    if (n < 3 || !steps || argc > 4 || (argc == 4 && !need_gpu)) {
        fprintf(stderr, "usage: stencil N STEPS [gpu]\n");
        return 2;
    }
    size_t cells = n * n;
    double *u = calloc(cells, sizeof *u), *a = calloc(cells, sizeof *a), *b = calloc(cells, sizeof *b);
    /* Without a usable device the loops run on the host and nobody notices. Ask before allocating: a
     * device can be visible although this binary has no code for it, and then the host loops would get
     * device addresses. */
    int on_host = 1;
#pragma omp target map(from : on_host)
    on_host = omp_is_initial_device();
    if (need_gpu && on_host) {
        fprintf(stderr, "FAIL: no device, the loops would run on the host\n");
        return 1;
    }
    int device = on_host ? omp_get_initial_device() : omp_get_default_device();
    double *d_a = omp_target_alloc(cells * sizeof *d_a, device);
    double *d_b = omp_target_alloc(cells * sizeof *d_b, device);
    if (!u || !a || !b || !d_a || !d_b) {
        fprintf(stderr, "FAIL: out of memory\n");
        return 1;
    }
    for (size_t j = 0; j < n; j++) /* a hot left edge */
        u[j * n] = a[j * n] = b[j * n] = 100.0;

    /* `target` without `teams distribute parallel for` is also correct, but runs on one thread. */
    int threads = 0;
#pragma omp target teams distribute parallel for reduction(max : threads) map(tofrom : threads)
    for (int k = 0; k < 100000; k++)
        threads = omp_get_num_teams() * omp_get_num_threads();
    if (need_gpu && threads < 2) {
        fprintf(stderr, "FAIL: the device loops run on one thread\n");
        return 1;
    }

    int host = omp_get_initial_device();
    double start = omp_get_wtime();
    if (omp_target_memcpy(d_a, u, cells * sizeof *u, 0, 0, device, host) ||
        omp_target_memcpy(d_b, u, cells * sizeof *u, 0, 0, device, host)) {
        fprintf(stderr, "FAIL: copy to the device\n");
        return 1;
    }
    double copied = omp_get_wtime();
    /* Swapping the two host variables is enough: the next region gets the other device address. */
    for (long s = 0; s < steps; s++) {
#pragma omp target teams distribute parallel for collapse(2) is_device_ptr(d_a, d_b) device(device)
        for (size_t j = 1; j < n - 1; j++)
            for (size_t i = 1; i < n - 1; i++)
                d_b[j * n + i] = 0.25 * (d_a[(j - 1) * n + i] + d_a[(j + 1) * n + i] +
                                         d_a[j * n + i - 1] + d_a[j * n + i + 1]);
        double *t = d_a;
        d_a = d_b;
        d_b = t;
    }
    double sum = 0.0;
#pragma omp target teams distribute parallel for reduction(+ : sum) is_device_ptr(d_a) device(device) \
    map(tofrom : sum)
    for (size_t k = 0; k < cells; k++)
        sum += d_a[k];
    double computed = omp_get_wtime();
    if (omp_target_memcpy(u, d_a, cells * sizeof *u, 0, 0, host, device)) {
        fprintf(stderr, "FAIL: copy from the device\n");
        return 1;
    }
    double end = omp_get_wtime();

    const double *expect = serial(n, steps, a, b);
    double worst = 0.0, expect_sum = 0.0;
    for (size_t k = 0; k < cells; k++) {
        worst = fmax(worst, fabs(u[k] - expect[k]));
        expect_sum += expect[k];
    }
    /* Contraction to FMA may differ between host and device: a tolerance, not equality. */
    if (!(worst <= 1e-10) || !(fabs(sum - expect_sum) <= 1e-10 * expect_sum)) {
        fprintf(stderr, "FAIL: largest error %.3e, sum %.17g instead of %.17g\n", worst, sum, expect_sum);
        return 1;
    }
    printf("ok: %zu x %zu, %ld steps on the %s\n", n, n, steps, on_host ? "host" : "device");
    printf("copy %.3f ms, compute %.3f ms, copy back %.3f ms\n", (copied - start) * 1e3,
           (computed - copied) * 1e3, (end - computed) * 1e3);
    omp_target_free(d_a, device);
    omp_target_free(d_b, device);
    free(u);
    free(a);
    free(b);
    return 0;
}
