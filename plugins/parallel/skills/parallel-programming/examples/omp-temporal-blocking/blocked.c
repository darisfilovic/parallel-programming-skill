/* Temporal blocking of a 5-point Jacobi stencil with overlapped tiles.
 *
 * A plain sweep moves the whole grid through memory in every step, so once memory bandwidth is the
 * limit, more threads do not help. Here every tile is copied into a private buffer together with a
 * border of DEPTH cells, advanced DEPTH steps while it is in cache, and only then written back. The
 * grid goes through memory once per DEPTH steps. The price is the border: neighboring tiles compute
 * it twice.
 *
 *   serial   the reference
 *   sweeps   "omp parallel for" on every sweep
 *   blocked  overlapped tiles, DEPTH steps per pass
 *
 * All versions share one row kernel, so the results must be identical bit for bit. Times include
 * neither allocation nor initialization, and are not asserted.
 *
 * Usage: blocked [NJ NI STEPS DEPTH TILE_J TILE_I]  (default 2002 2002 64 8 128 256)
 * Exit 0 ok, 1 results differ, 2 bad arguments, 3 allocation failed. */
#include <errno.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DIM 20000
#define MAX_STEPS 1000000
#define MAX_DEPTH 256
#define LINE 64
#define PAGE 4096

typedef struct {
    size_t nj, ni;
    long steps, depth, tile_j, tile_i;
    double *x, *y; /* nj * ni values each, row major */
} grid;

static size_t min_size(size_t a, size_t b) { return a < b ? a : b; }
/* a - b, but not below the first row or column */
static size_t sub_clamp(size_t a, size_t b, size_t floor) { return a > b + floor ? a - b : floor; }

/* Same split of the rows as in the sweeps, so that each page is touched first by its later user. */
static void init(const grid *g)
{
#pragma omp parallel for default(none) shared(g) schedule(static)
    for (size_t j = 0; j < g->nj; j++)
        for (size_t i = 0; i < g->ni; i++)
            g->x[j * g->ni + i] = g->y[j * g->ni + i] = (double)((j * 31 + i * 17) % 101);
}

/* Cells [lo, hi) of one row; mid points to column 0, rows are "stride" values apart. */
static inline void sweep_row(const double *restrict mid, double *restrict out, size_t stride,
                             size_t lo, size_t hi)
{
    const double *up = mid - stride, *down = mid + stride;
    for (size_t i = lo; i < hi; i++)
        out[i] = 0.2 * (mid[i] + mid[i - 1] + mid[i + 1] + up[i] + down[i]);
}

static double *solve_serial(const grid *g)
{
    double *x = g->x, *y = g->y;
    for (long s = 0; s < g->steps; s++) {
        for (size_t j = 1; j < g->nj - 1; j++)
            sweep_row(x + j * g->ni, y + j * g->ni, g->ni, 1, g->ni - 1);
        double *t = x;
        x = y;
        y = t;
    }
    return x;
}

static double *solve_sweeps(const grid *g)
{
    double *x = g->x, *y = g->y;
    for (long s = 0; s < g->steps; s++) {
#pragma omp parallel for default(none) shared(g, x, y) schedule(static)
        for (size_t j = 1; j < g->nj - 1; j++)
            sweep_row(x + j * g->ni, y + j * g->ni, g->ni, 1, g->ni - 1);
        double *t = x;
        x = y;
        y = t;
    }
    return x;
}

/* Advance the interior cells [jlo, jhi) x [ilo, ihi) by k steps: read x, write y. a and b are the
 * private buffers of this thread, "width" values per row. */
static void advance_tile(const grid *g, const double *x, double *y, size_t jlo, size_t jhi,
                         size_t ilo, size_t ihi, size_t k, double *a, double *b, size_t width)
{
    size_t border = k;
#ifdef BLOCKED_BREAK
    border = k - 1; /* one cell too thin: the outermost cells read stale neighbors */
#endif
    /* The tile and its border, cut off at the edge of the grid. */
    const size_t j0 = sub_clamp(jlo, border, 0), j1 = min_size(jhi + border, g->nj);
    const size_t i0 = sub_clamp(ilo, border, 0), i1 = min_size(ihi + border, g->ni);
    const size_t n = i1 - i0;
    /* Fill both buffers: the fixed cells on the edge of the grid are read from either of them. */
    for (size_t j = j0; j < j1; j++) {
        memcpy(a + (j - j0) * width, x + j * g->ni + i0, n * sizeof *a);
        memcpy(b + (j - j0) * width, x + j * g->ni + i0, n * sizeof *b);
    }
    for (size_t s = 1; s <= k; s++) {
        /* Each step makes the outermost ring of the border stale, so the range shrinks by one cell
         * per step and ends at the tile itself. */
        const size_t left = k - s;
        const size_t cj0 = sub_clamp(jlo, left, j0 + 1), cj1 = min_size(jhi + left, j1 - 1);
        const size_t ci0 = sub_clamp(ilo, left, i0 + 1), ci1 = min_size(ihi + left, i1 - 1);
        for (size_t j = cj0; j < cj1; j++)
            sweep_row(a + (j - j0) * width, b + (j - j0) * width, width, ci0 - i0, ci1 - i0);
        double *t = a;
        a = b;
        b = t;
    }
    for (size_t j = jlo; j < jhi; j++)
        memcpy(y + j * g->ni + ilo, a + (j - j0) * width + (ilo - i0), (ihi - ilo) * sizeof *y);
}

static double *solve_blocked(const grid *g)
{
    double *x = g->x, *y = g->y;
    const size_t tj = (size_t)g->tile_j, ti = (size_t)g->tile_i, depth = (size_t)g->depth;
    /* Rows of whole cache lines. Large tiles are cut to the grid. */
    const size_t rows = min_size(tj + 2 * depth, g->nj);
    const size_t width = (min_size(ti + 2 * depth, g->ni) + LINE / 8 - 1) / (LINE / 8) * (LINE / 8);
    const size_t bytes = rows * width * sizeof(double);
    /* Half a page between equal positions in a and b: a load that follows a store to an address
     * with the same low 12 bits waits for it on many x86 cores. */
    const size_t offset = (bytes + PAGE - 1) / PAGE * PAGE + PAGE / 2;
    const size_t total = (offset + bytes + PAGE - 1) / PAGE * PAGE;
    int failed = 0;
#pragma omp parallel default(none) shared(g, x, y, failed) \
    firstprivate(tj, ti, depth, width, offset, total)
    {
        char *buffer = aligned_alloc(PAGE, total);
        if (buffer == NULL) {
#pragma omp atomic write
            failed = 1;
        }
#pragma omp barrier
        int stop;
#pragma omp atomic read
        stop = failed;
        const size_t steps = (size_t)g->steps;
        for (size_t done = 0; !stop && done < steps; done += depth) {
            const size_t k = min_size(depth, steps - done);
            /* Tiles only read x and write their own cells of y, so their order does not matter. */
#pragma omp for collapse(2) schedule(static)
            for (size_t j = 1; j < g->nj - 1; j += tj)
                for (size_t i = 1; i < g->ni - 1; i += ti)
                    advance_tile(g, x, y, j, min_size(j + tj, g->nj - 1), i,
                                 min_size(i + ti, g->ni - 1), k, (double *)(void *)buffer,
                                 (double *)(void *)(buffer + offset), width);
#pragma omp single
            {
                double *t = x;
                x = y;
                y = t;
            }
        }
        free(buffer);
    }
    return failed ? NULL : x;
}

static int run(const char *name, double *(*solve)(const grid *), const grid *g, double *ref)
{
    init(g);
    double t = omp_get_wtime();
    const double *result = solve(g);
    t = omp_get_wtime() - t;
    if (result == NULL) {
        fprintf(stderr, "allocation of the tile buffers failed\n");
        return 3;
    }
    double updates = (double)(g->nj - 2) * (double)(g->ni - 2) * (double)g->steps;
    printf("%-8s %10.3f ms %8.2f billion updates/s\n", name, 1e3 * t, 1e-9 * updates / t);
    size_t bytes = g->nj * g->ni * sizeof *ref;
    if (solve == solve_serial) {
        memcpy(ref, result, bytes);
        /* The kernel is shared, so check it once by hand: cell (1, 5) starts as 15 with the
         * neighbors 99, 32, 85 and 46. */
        if (g->nj == 3 && g->ni == 9 && g->steps == 1 && ref[9 + 5] != 0.2 * 277.0) {
            fprintf(stderr, "FAIL: cell (1, 5) is %g, expected 55.4\n", ref[9 + 5]);
            return 1;
        }
    } else if (memcmp(ref, result, bytes) != 0) {
        fprintf(stderr, "FAIL: %s differs from the serial result\n", name);
        return 1;
    }
    return 0;
}

static int parse(const char *s, long min, long max, long *out)
{
    char *end;
    errno = 0;
    *out = strtol(s, &end, 10);
    return s[0] >= '0' && s[0] <= '9' && *end == '\0' && errno == 0 && *out >= min && *out <= max;
}

int main(int argc, char *argv[])
{
    long v[6] = {2002, 2002, 64, 8, 128, 256};
    static const long lo[6] = {3, 3, 1, 1, 1, 1};
    static const long hi[6] = {MAX_DIM, MAX_DIM, MAX_STEPS, MAX_DEPTH, MAX_DIM, MAX_DIM};
    int ok = argc == 1 || argc == 7;
    for (int i = 1; ok && i < argc; i++)
        ok = parse(argv[i], lo[i - 1], hi[i - 1], &v[i - 1]);
    if (!ok) {
        fprintf(stderr, "usage: %s [NJ NI STEPS DEPTH TILE_J TILE_I]\n", argv[0]);
        return 2;
    }
    grid g = {.nj = (size_t)v[0], .ni = (size_t)v[1], .steps = v[2],
              .depth = v[3], .tile_j = v[4], .tile_i = v[5]};
    size_t cells = g.nj * g.ni;
    int rc = 3;
    double *ref = malloc(cells * sizeof *ref);
    g.x = malloc(cells * sizeof *g.x);
    g.y = malloc(cells * sizeof *g.y);
    if (ref == NULL || g.x == NULL || g.y == NULL) {
        fprintf(stderr, "allocation failed for %ld x %ld\n", v[0], v[1]);
        goto out;
    }
    printf("%ld x %ld, %ld steps, depth %ld, tiles %ld x %ld, up to %d threads\n", v[0], v[1], v[2],
           v[3], v[4], v[5], omp_get_max_threads());
    rc = run("serial", solve_serial, &g, ref);
    if (rc == 0)
        rc = run("sweeps", solve_sweeps, &g, ref);
    if (rc == 0)
        rc = run("blocked", solve_blocked, &g, ref);
    if (rc == 0)
        puts("ok: both versions match the serial result bit for bit");
out:
    free(ref);
    free(g.x);
    free(g.y);
    return rc;
}
