/* Tests every sum version that this CPU can run and prints error and time.
 * Usage: simd_sum [n], default 1048576.
 * Exit status: 0 ok, 1 wrong result, 2 usage, 3 out of memory. */
#include "simd_sum.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1e3 * (double)t.tv_sec + 1e-6 * (double)t.tv_nsec;
}

static int expect(const char *version, const char *what, size_t n, double got, double want)
{
    if (got == want || (isnan(got) && isnan(want)))
        return 0;
    fprintf(stderr, "FAIL: %s: %s, n = %zu: %.17g, expected %.17g\n", version, what, n, got, want);
    return 1;
}

/* Small cases with a known exact sum. The buffer has exactly n elements after the offset, so
 * AddressSanitizer sees any access past the end. */
static int small_cases(const sum_version *v)
{
    int bad = 0;
    for (size_t offset = 0; offset < 4; offset++)
        for (size_t n = 0; n <= 35; n++) {
            double *buf = malloc((offset + n + 1) * sizeof *buf), *x;
            if (!buf)
                return 3;
            /* Shift by one so that x + n is the end of the allocation. */
            x = buf + 1 + offset;
            for (size_t i = 0; i < n; i++)
                x[i] = (double)(i + 1);
            bad |= expect(v->name, "1 + 2 + ... + n", n, v->fn(x, n), (double)(n * (n + 1) / 2));

            /* 1e100 and -1e100 at the ends, ones between them: a plain sum, a lost lane
             * correction or a plain final addition all return something else than n - 2. */
            if (n >= 2) {
                for (size_t i = 0; i < n; i++)
                    x[i] = 1.0;
                x[0] = 1e100;
                x[n - 1] = -1e100;
                bad |= expect(v->name, "cancellation", n, v->fn(x, n), (double)(n - 2));
                if (n > 2) { /* large terms after a small sum */
                    x[0] = 1.0;
                    x[n / 2] = 1e100;
                    bad |= expect(v->name, "small before large", n, v->fn(x, n), (double)(n - 2));
                    x[0] = 1e100;
                }
                x[n / 2] = INFINITY;
                bad |= expect(v->name, "infinity", n, v->fn(x, n), INFINITY);
                x[0] = NAN;
                bad |= expect(v->name, "NaN", n, v->fn(x, n), NAN);
            }
            free(buf);
        }
    return bad;
}

static double timed(sum_fn *f, const double *x, size_t n, double *best)
{
    sum_fn *volatile call = f; /* keeps the compiler from hoisting the call */
    double s = 0.0;
    *best = INFINITY;
    for (int r = 0; r < 20; r++) {
        double t = now_ms();
        s = call(x, n);
        t = now_ms() - t;
        if (t < *best)
            *best = t;
    }
    return s;
}

int main(int argc, char **argv)
{
    size_t n = (size_t)1 << 20;
    if (argc > 1) {
        char *end;
        errno = 0;
        long v = strtol(argv[1], &end, 10);
        if (argc > 2 || errno || end == argv[1] || *end || v < 1 || v > 1L << 27) {
            fprintf(stderr, "usage: simd_sum [n, 1 to 134217728]\n");
            return 2;
        }
        n = (size_t)v;
    }
    double *x = malloc(n * sizeof *x);
    if (!x) {
        fprintf(stderr, "allocation failed for n = %zu\n", n);
        return 3;
    }
    /* Half large, half small terms. 0.1 and 1e-10 are not exact in binary, so the reference is
     * count times value, rounded once per product. */
    for (size_t i = 0; i < n; i++)
        x[i] = i < n / 2 ? 0.1 : 1e-10;
    double want = 0.1 * (double)(n / 2) + 1e-10 * (double)(n - n / 2), t;

    sum_version v[MAX_SUM_VERSIONS];
    size_t count = sum_versions(v), best = 0;
    while (!v[best].supported) /* the scalar version always is */
        best++;
    printf("best version for this CPU: %s\n", v[best].name);
    int bad = 0;
    double s = timed(sum_plain, x, n, &t);
    printf("%-8s error %8.1e  %7.3f ms\n", "plain", fabs(s - want) / want, t);
    for (size_t k = 0; k < count; k++) {
        if (!v[k].supported) {
            printf("%-8s SKIPPED: not supported by this CPU\n", v[k].name);
            continue;
        }
        int rc = small_cases(&v[k]);
        if (rc == 3) {
            fprintf(stderr, "allocation failed in the small cases\n");
            free(x);
            return 3;
        }
        s = timed(v[k].fn, x, n, &t);
        double err = fabs(s - want) / want;
        printf("%-8s error %8.1e  %7.3f ms\n", v[k].name, err, t);
        if (err > 4e-16) {
            fprintf(stderr, "FAIL: %s: relative error %.1e\n", v[k].name, err);
            rc = 1;
        }
        bad |= rc;
    }
    free(x);
    return bad;
}
