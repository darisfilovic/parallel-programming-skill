/* Measure sustainable memory bandwidth with a triad kernel, a[i] = b[i] + s * c[i].
 *
 * This is an own, minimal kernel in the style of STREAM, not the STREAM benchmark: results
 * from it must not be published as "STREAM results". For reportable numbers run the real
 * STREAM (https://www.cs.virginia.edu/stream/) under its run rules.
 *
 * Usage: triad N_ELEMENTS REPS [LLC_BYTES]
 *   N_ELEMENTS  doubles per array (three arrays are allocated)
 *   REPS        timed repetitions after one untimed warm-up
 *   LLC_BYTES   total last-level cache of all cores used (sum over sockets and, on AMD,
 *               over CCDs). Each array must be at least 4x this, or the run measures cache
 *               bandwidth, not memory bandwidth. When omitted, sysconf is tried on glibc,
 *               but it reports ONE L3 instance (one socket or one CCD), which is too small
 *               on multi-socket and multi-CCD machines: pass the total instead.
 *
 * The result line ends with "dram", "cache-resident" or "llc-unknown", so scripts that read
 * stdout see whether the number is a memory bandwidth at all.
 *
 * Exit status: 0 measured and verified, 1 wrong result, 2 bad arguments, 3 out of memory or
 * output error.
 * Rates are decimal GB/s (1e9 bytes/s), as STREAM prints decimal MB/s. */
#include <errno.h>
#include <limits.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ALIGN 64

static int parse_long(const char *s, long long min, long long max, long long *out) {
    char *end = NULL;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < min || v > max) return -1;
    *out = v;
    return 0;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* aligned_alloc needs a size that is a multiple of the alignment. */
static double *alloc_array(size_t n) {
    size_t bytes = n * sizeof(double);
    bytes = (bytes + ALIGN - 1) / ALIGN * ALIGN;
    return aligned_alloc(ALIGN, bytes);
}

static long long detect_llc(void) {
#if defined(_SC_LEVEL3_CACHE_SIZE) && !defined(TRIAD_NO_LLC_DETECT)
    long v = sysconf(_SC_LEVEL3_CACHE_SIZE);
    if (v > 0) return v;
#endif
    return 0; /* unknown */
}

static void triad(double *restrict a, const double *restrict b, const double *restrict c,
                  double s, long long n) {
#pragma omp parallel for schedule(static) default(none) shared(a, b, c, s, n)
    for (long long i = 0; i < n; i++) a[i] = b[i] + s * c[i];
}

int main(int argc, char **argv) {
    long long n, reps, llc = 0;
    /* Three arrays of n doubles must fit in size_t bytes. */
    const long long max_n = (long long)(SIZE_MAX / (3 * sizeof(double)) < (size_t)LLONG_MAX
                                            ? SIZE_MAX / (3 * sizeof(double))
                                            : (size_t)LLONG_MAX);
    if (argc < 3 || argc > 4 || parse_long(argv[1], 1, max_n, &n) != 0 ||
        parse_long(argv[2], 1, 1000000, &reps) != 0 || /* reps fits the timing array */
        (argc == 4 && parse_long(argv[3], 1, LLONG_MAX, &llc) != 0)) {
        fprintf(stderr, "usage: %s N_ELEMENTS REPS [LLC_BYTES]  (all positive integers)\n",
                argv[0]);
        return 2;
    }
    const char *llc_src = argc == 4 ? "argument" : "sysconf, one L3 instance";
    if (argc != 4) llc = detect_llc();
    if (llc == 0) llc_src = "unknown";

    double *a = alloc_array((size_t)n), *b = alloc_array((size_t)n), *c = alloc_array((size_t)n);
    if (!a || !b || !c) {
        fprintf(stderr, "cannot allocate 3 arrays of %lld doubles\n", n);
        free(a), free(b), free(c);
        return 3;
    }
    /* First touch in parallel with the same static schedule as the kernel, so each page
     * lands on the NUMA node of the thread that later streams through it. */
#pragma omp parallel for schedule(static) default(none) shared(a, b, c, n)
    for (long long i = 0; i < n; i++) {
        a[i] = 0.0;
        b[i] = 1.0;
        c[i] = 2.0;
    }

    const double s = 3.0;
    double *t = malloc((size_t)reps * sizeof *t);
    if (!t) {
        fprintf(stderr, "cannot allocate the timing array\n");
        free(a), free(b), free(c);
        return 3;
    }
    triad(a, b, c, s, n); /* warm-up: thread start-up, TLB, caches */
    for (long long r = 0; r < reps; r++) {
        double t0 = omp_get_wtime();
        triad(a, b, c, s, n);
        t[r] = omp_get_wtime() - t0;
    }

#ifdef TRIAD_INJECT_ERROR
    /* Test builds only: 0, 1 or 2 corrupts the first, middle or last element, so the check
     * is proven to cover the whole array. */
    a[TRIAD_INJECT_ERROR == 0 ? 0 : TRIAD_INJECT_ERROR == 1 ? n / 2 : n - 1] = 0.0;
#endif
    /* 1 + 3 * 2 = 7 is exact in binary floating point, so compare exactly. */
    long long bad = 0;
    for (long long i = 0; i < n; i++)
        if (a[i] != 7.0) bad++;

    qsort(t, (size_t)reps, sizeof t[0], cmp_double);
    double array_bytes = (double)n * sizeof(double);
    /* STREAM counting: read b and c, write a = 24 bytes per iteration. Without
     * non-temporal stores the CPU first reads each line of a (write-allocate): 32 bytes. */
    double moved = 3.0 * array_bytes, moved_wa = 4.0 * array_bytes;

    /* Median of an even count is the mean of the two middle times. */
    double median = reps % 2 ? t[reps / 2] : 0.5 * (t[reps / 2 - 1] + t[reps / 2]);
    const char *regime = llc == 0                             ? "llc-unknown"
                         : array_bytes < 4.0 * (double)llc ? "cache-resident"
                                                            : "dram";

    printf("threads %d  n %lld  array %.3f MB  llc %.3f MB (%s)\n", omp_get_max_threads(), n,
           array_bytes / 1e6, (double)llc / 1e6, llc_src);
    printf("triad best %.2f GB/s  median %.2f GB/s  (24 B/iter)  write-allocate %.2f GB/s "
           "(32 B/iter)  runs %lld  %s\n",
           moved / t[0] / 1e9, moved / median / 1e9, moved_wa / t[0] / 1e9, reps, regime);
    if (argc != 4 && llc > 0)
        fprintf(stderr, "note: sysconf gives one L3 instance; on several sockets or CCDs pass "
                        "the total as LLC_BYTES\n");
    if (llc == 0)
        fprintf(stderr, "warning: last-level cache size unknown; pass LLC_BYTES and make each "
                        "array at least 4x that size\n");
    else if (array_bytes < 4.0 * (double)llc)
        fprintf(stderr, "warning: each array is smaller than 4x the last-level cache; this "
                        "measures cache bandwidth, not memory bandwidth\n");
    if (reps < 5)
        fprintf(stderr, "warning: %lld timed runs are too few for a stable result\n", reps);

    free(t);
    free(a), free(b), free(c);
    if (bad) {
        fprintf(stderr, "verification failed: %lld wrong elements\n", bad);
        return 1;
    }
    printf("check ok\n");
    if (fflush(stdout) != 0 || ferror(stdout)) return 3; /* e.g. disk full */
    return 0;
}
