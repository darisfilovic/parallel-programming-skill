/* Accurate and reproducible sums of doubles. The methods follow the global sum discussion in
 * Robey and Zamora, chapter 5; the code is written from the published algorithms (Kahan 1965,
 * Neumaier 1974, two-sum by Knuth and Moller).
 *
 * All of them depend on strict IEEE semantics. -ffast-math, -Ofast or -fassociative-math let the
 * compiler simplify (t - s) - y to zero, which turns every compensated sum back into a plain
 * one, and -ffinite-math-only deletes the isfinite() checks. Builds with a flag that defines a
 * macro stop here. clang defines nothing for -fassociative-math or -funsafe-math-optimizations,
 * so there a pragma turns reassociation off for this file. gcc 11 and older define nothing for
 * those two either and are not protected.
 *
 * An infinite or NaN term, or an overflow, makes the correction NaN. The functions then return
 * the plain sum, so an infinity stays an infinity. */
#ifndef SUMS_H
#define SUMS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#if (defined(__FAST_MATH__) || defined(__ASSOCIATIVE_MATH__) ||                                    \
     (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)) &&                                   \
    !defined(SUMS_ALLOW_FAST_MATH)
#error "compensated sums need strict floating point: build without -ffast-math and -Ofast"
#endif
#if defined(__clang__) && !defined(SUMS_ALLOW_FAST_MATH)
#pragma clang fp reassociate(off)
#endif

/* A value hi + lo with |lo| at most about half a unit in the last place of hi. */
typedef struct {
    double hi, lo;
} dd;

/* a + b = hi + lo exactly, for any order of magnitudes (6 operations, no branch). */
static inline dd two_sum(double a, double b)
{
    double s = a + b, bb = s - a;
    return (dd){s, (a - (s - bb)) + (b - bb)};
}

/* Adds two double-double values. Commutative, but not exactly associative. */
static inline dd dd_add(dd a, dd b)
{
    dd s = two_sum(a.hi, b.hi);
    if (!isfinite(s.hi))
        return (dd){s.hi, 0.0};
    return two_sum(s.hi, s.lo + (a.lo + b.lo));
}

static inline double sum_plain(const double *x, size_t n)
{
    double s = 0.0;
    for (size_t i = 0; i < n; i++)
        s += x[i];
    return s;
}

/* More digits only where long double is wider than double: 80 bits on x86 Linux and macOS,
 * 128-bit software (slow) on AArch64 Linux, plain double on Apple silicon and with MSVC. */
static inline double sum_long_double(const double *x, size_t n)
{
    long double s = 0.0L;
    for (size_t i = 0; i < n; i++)
        s += x[i];
    return (double)s;
}

/* Recursive halving with a plain loop at the leaves: any n, no scratch array, and the error
 * grows with log n instead of n. */
static inline double sum_pairwise(const double *x, size_t n)
{
    if (n <= 128)
        return sum_plain(x, n);
    size_t half = n / 2;
    return sum_pairwise(x, half) + sum_pairwise(x + half, n - half);
}

/* Kahan: loses the correction when a term is larger than the running sum. */
static inline double sum_kahan(const double *x, size_t n)
{
    double s = 0.0, c = 0.0;
    for (size_t i = 0; i < n; i++) {
        double y = x[i] - c, t = s + y;
        c = (t - s) - y;
        s = t;
    }
    return isfinite(s) ? s : sum_plain(x, n);
}

/* Neumaier: also correct when a term is larger than the running sum. */
static inline double sum_neumaier(const double *x, size_t n)
{
    double s = 0.0, c = 0.0;
    for (size_t i = 0; i < n; i++) {
        double t = s + x[i];
        c += fabs(s) >= fabs(x[i]) ? (s - t) + x[i] : (x[i] - t) + s;
        s = t;
    }
    return isfinite(s + c) ? s + c : sum_plain(x, n);
}

/* Two-sum in independent lanes, so the compiler can vectorize it without reordering anything.
 * Same accuracy class as Neumaier. The result is a dd, ready to be combined across threads or
 * ranks with dd_add. */
#define LANES 8
static inline dd sum_dd(const double *x, size_t n)
{
    double s[LANES] = {0.0}, c[LANES] = {0.0};
    size_t i = 0;
    for (; i + LANES <= n; i += LANES)
        for (size_t k = 0; k < LANES; k++) {
            dd t = two_sum(s[k], x[i + k]);
            s[k] = t.hi;
            c[k] += t.lo;
        }
    dd r = {0.0, 0.0};
    for (size_t k = 0; k < LANES; k++)
        r = dd_add(r, two_sum(s[k], c[k]));
    for (; i < n; i++)
        r = dd_add(r, (dd){x[i], 0.0});
    return isfinite(r.hi) ? r : (dd){sum_plain(x, n), 0.0};
}

/* Exactly m * v as a dd (m must be exact in double). */
static inline dd two_prod(double m, double v)
{
    double p = m * v;
    return (dd){p, fma(m, v, -p)};
}

/* Leblanc-like data: a high state followed by a low state, nine orders of magnitude apart. */
#define HIGH 1.0e-1
#define LOW 1.0e-10
static inline double leblanc(size_t i, size_t n)
{
    return i < n / 2 ? HIGH : LOW;
}

/* The sum of that data by multiplication, with about 32 digits. */
static inline dd leblanc_exact(size_t n)
{
    return dd_add(two_prod((double)(n / 2), HIGH), two_prod((double)(n - n / 2), LOW));
}

/* Data that cancels: random magnitudes over 97 binary orders, then the same values negated in
 * reverse order. The exact sum is 0, so what a dd sum returns is only its rounding error,
 * which depends on the grouping. A test of bitwise reproducibility needs that: on easy data every
 * accurate method rounds to the same double. */
static inline double cancelling(size_t i, size_t n)
{
    size_t k = i < n / 2 ? i : n - 1 - i;
    if (k == n / 2)
        return 0.0; /* odd n: the middle element has no partner and would hide the rest */
    uint64_t z = ((uint64_t)k + 1) * 0x9E3779B97F4A7C15u; /* splitmix64, seeded by the index */
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
    z ^= z >> 31;
    double v = ldexp((double)(z >> 11), -(int)((z & 0x7ff) % 97));
    return i < n / 2 ? v : -v;
}

/* (s - exact) / exact without losing the difference to rounding. */
static inline double rel_error(double s, dd exact)
{
    return ((s - exact.hi) - exact.lo) / exact.hi;
}

#endif
