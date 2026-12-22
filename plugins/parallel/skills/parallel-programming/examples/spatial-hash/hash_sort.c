/* Sorting with a spatial perfect hash, compared with qsort.
 *
 * Works only when the keys are known to be at least MIN_DIFF apart: then bucket
 * (x - min) / width holds at most one key, and one sweep over the buckets reads the keys in
 * order. Linear in keys plus buckets, no comparisons. Four details matter:
 *   - the table needs (max - min) / width + 1 buckets; without the + 1 (as printed in the book)
 *     the largest key is written past the end;
 *   - the width must be a little below MIN_DIFF: 0.3 / 0.1 is 2.9999999999999996 in double, so
 *     with width 0.1 the keys 0.2 and 0.3 would share bucket 2;
 *   - a bucket that is already taken means the spacing assumption is false: that must be an
 *     error, otherwise keys silently disappear;
 *   - memory follows the key range, so a few outliers can make the table huge.
 *
 * Usage: hash_sort [N]  (default 2^20). Exit 0 ok, 1 wrong result, 2 bad arguments, 3 allocation
 * or clock failure. */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MIN_DIFF 2.0
#define SHRINK 0.999999 /* bucket width / min_diff: covers rounding for up to 2^31 buckets */
#define MAX_N ((size_t)1 << 26)

static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return NAN;
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* Test builds (-DHASH_TESTING) make the k-th malloc fail when HASH_FAIL_ALLOC=k. */
static void *xmalloc(size_t bytes)
{
#ifdef HASH_TESTING
    static long calls = 0, fail_at = -1;
    if (fail_at < 0) {
        const char *e = getenv("HASH_FAIL_ALLOC");
        fail_at = e != NULL ? strtol(e, NULL, 10) : 0;
    }
    if (++calls == fail_at)
        return NULL;
#endif
    return malloc(bytes);
}

enum { SORT_OK, SORT_COLLISION, SORT_RANGE, SORT_NOMEM };

/* Sorts n keys into out. max_buckets limits the memory. NaN and infinite keys are SORT_RANGE. */
static int hash_sort(const double *restrict x, size_t n, double min_diff, size_t max_buckets,
                     double *restrict out)
{
    if (n == 0)
        return SORT_OK;
    double lo = x[0], hi = x[0];
    for (size_t i = 0; i < n; i++) {
        if (!isfinite(x[i]))
            return SORT_RANGE;
        lo = fmin(lo, x[i]);
        hi = fmax(hi, x[i]);
    }
    double width = SHRINK * min_diff, top = (hi - lo) / width;
    if (!(top < (double)max_buckets)) /* before the cast: too large a double is undefined */
        return SORT_RANGE;
    size_t buckets = (size_t)top + 1;
    int32_t *hash = xmalloc(buckets * sizeof *hash);
    if (hash == NULL)
        return SORT_NOMEM;
    memset(hash, -1, buckets * sizeof *hash); /* all bytes 0xff: every entry is -1 */
    int rc = SORT_OK;
    for (size_t i = 0; i < n; i++) {
        size_t b = (size_t)((x[i] - lo) / width);
        if (hash[b] >= 0) {
            rc = SORT_COLLISION;
            goto done;
        }
        hash[b] = (int32_t)i;
    }
    size_t m = 0;
    for (size_t b = 0; b < buckets; b++)
        if (hash[b] >= 0)
            out[m++] = x[hash[b]];
done:
    free(hash);
    return rc;
}

static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int argc, char *argv[])
{
    size_t n = (size_t)1 << 20;
    if (argc > 1) {
        char *end;
        errno = 0;
        unsigned long long v = strtoull(argv[1], &end, 10);
        if (argc > 2 || argv[1][0] < '0' || argv[1][0] > '9' || errno != 0 || *end != '\0' ||
            v == 0 || v > MAX_N) {
            fprintf(stderr, "usage: %s [N 1..%zu]\n", argv[0], MAX_N);
            return 2;
        }
        n = (size_t)v;
    }
    int rc = 3;
    double *x = xmalloc(n * sizeof *x), *a = xmalloc(n * sizeof *a);
    if (x == NULL || a == NULL) {
        fprintf(stderr, "allocation failed for N = %zu\n", n);
        goto out;
    }
    /* Cell edges of a 1D mesh with cell sizes 2, 4, 8, 16 or 32, shuffled. */
    uint64_t s = 12345;
    double pos = -1000.5; /* negative, and off the bucket grid */
    for (size_t i = 0; i < n; i++) {
        s = s * 6364136223846793005u + 1442695040888963407u; /* 64-bit LCG, high bits used */
        x[i] = pos;
        pos += (double)(2 << (s >> 33) % 5);
    }
    for (size_t k = n; k > 1; k--) {
        s = s * 6364136223846793005u + 1442695040888963407u;
        size_t r = (size_t)((s >> 33) % k);
        double t = x[k - 1];
        x[k - 1] = x[r];
        x[r] = t;
    }

    double t0 = now();
    int st = hash_sort(x, n, MIN_DIFF, 32 * n, a);
    double t1 = now();
    if (st != SORT_OK) {
        fprintf(stderr, st == SORT_NOMEM ? "allocation failed for the hash table\n"
                                         : "FAIL: hash sort rejected valid keys\n");
        rc = st == SORT_NOMEM ? 3 : 1;
        goto out;
    }
    double t2 = now();
    qsort(x, n, sizeof *x, cmp);
    double t3 = now();
    if (!(t1 >= t0) || !(t3 >= t2)) {
        fprintf(stderr, "clock_gettime failed\n");
        goto out;
    }
    printf("n %zu: hash sort %.3f ms, qsort %.3f ms\n", n, 1e3 * (t1 - t0), 1e3 * (t3 - t2));

    rc = 1;
    if (memcmp(x, a, n * sizeof *x) != 0) {
        fprintf(stderr, "FAIL: hash sort and qsort differ\n");
        goto out;
    }
    /* The cases that must be refused: spacing below MIN_DIFF, an outlier, NaN, infinity. */
    const double close[3] = {0.0, 5.0, 4.5}, outlier[2] = {0.0, 1e300};
    const double nan_key[2] = {1.0, NAN}, inf_key[2] = {1.0, INFINITY};
    double r[1000], tenths[1000];
    st = hash_sort(close, 3, MIN_DIFF, 100, r);
    if (st == SORT_NOMEM) {
        fprintf(stderr, "allocation failed for the hash table\n");
        rc = 3;
        goto out;
    }
    if (st != SORT_COLLISION ||
        hash_sort(outlier, 2, MIN_DIFF, 100, r) != SORT_RANGE ||
        hash_sort(nan_key, 2, MIN_DIFF, 100, r) != SORT_RANGE ||
        hash_sort(inf_key, 2, MIN_DIFF, 100, r) != SORT_RANGE) {
        fprintf(stderr, "FAIL: invalid keys were not refused\n");
        goto out;
    }
    /* Far from zero, and all negative. The bucket limit is tight, so the table must start at the
     * smallest key. */
    const double far[3] = {1e6 + 5.0, 1e6, 1e6 + 2.5}, neg[3] = {-3.0, -8.0, -5.5};
    if (hash_sort(far, 3, MIN_DIFF, 3, r) != SORT_OK || r[0] != far[1] || r[1] != far[2] ||
        r[2] != far[0] || hash_sort(neg, 3, MIN_DIFF, 3, r) != SORT_OK || r[0] != neg[1] ||
        r[1] != neg[2] || r[2] != neg[0]) {
        fprintf(stderr, "FAIL: shifted keys are refused or sorted wrongly\n");
        goto out;
    }
    /* A collision with the key at index 0. */
    const double first[2] = {0.0, 1.0};
    if (hash_sort(first, 2, MIN_DIFF, 100, r) != SORT_COLLISION) {
        fprintf(stderr, "FAIL: invalid keys were not refused\n");
        goto out;
    }
    /* A spacing that double cannot represent: valid keys must not be refused. */
    for (int i = 0; i < 1000; i++)
        tenths[999 - i] = 0.1 * i;
    st = hash_sort(tenths, 1000, 0.1, 2000, r);
    for (int i = 0; st == SORT_OK && i < 1000; i++)
        if (r[i] != tenths[999 - i])
            st = SORT_RANGE;
    if (st != SORT_OK) {
        fprintf(stderr, "FAIL: keys 0.1 apart were refused or not sorted\n");
        goto out;
    }
    printf("ok: sorted order matches qsort; collisions, outliers, NaN and infinity are refused\n");
    rc = 0;
out:
    free(x);
    free(a);
    return rc;
}
