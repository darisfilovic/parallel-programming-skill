/* Neighbour finding on a cell-based AMR mesh with spatial hashes.
 *
 * The mesh is a random quadtree: BASE x BASE coarse cells, each split up to LEVMAX times. Cells
 * are stored in random order as (i, j, level) with i, j counted at the cell's own level. For each
 * cell the four neighbours are the cells that cover the fine-grid point just outside its lower
 * left corner (left, bottom), or just outside its lower right / upper left corner (right, top). A
 * cell at the domain edge is its own neighbour, as in Robey and Zamora, chapter 5.
 *
 *   perfect   one bucket per finest-level cell; each cell writes every bucket it covers. No
 *             collisions, one read per query, but memory grows 4x with each extra level.
 *   compact   open addressing with a load factor of at most 0.5; each cell writes one entry,
 *             keyed by its lower left corner. A query tries that corner at each level. Memory
 *             follows the number of cells, not the finest grid.
 *
 * Both are compared with an O(N^2) search on small meshes and with each other on all. Errors in
 * the book's version avoided here: levtable allocated in bytes instead of ints, and int products
 * for the grid size.
 *
 * Usage: amr_neighbors [BASE] [LEVMAX]  (default 64 4). Exit 0 ok, 1 results differ, 2 bad
 * arguments, 3 allocation or clock failure. */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_BASE 1024
#define MAX_LEV 8
#define BRUTE_LIMIT 20000 /* cells: above this the O(N^2) check is skipped */

typedef struct {
    int *i, *j, *level;
    size_t n;
    int base, levmax;
} mesh;

typedef struct {
    int left, right, bottom, top;
} nbr;

typedef struct {
    uint64_t key;
    int cell; /* -1: empty */
} slot;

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

/* Small deterministic generator (splitmix64), so every run builds the same mesh. */
static uint64_t rng(uint64_t *state)
{
    uint64_t z = (*state += 0x9E3779B97F4A7C15u);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
    return z ^ (z >> 31);
}

/* Emits cell (i, j, lev) or splits it into four. With m->i NULL it only counts. */
static void refine(mesh *m, int i, int j, int lev, uint64_t *state)
{
    if (lev < m->levmax && rng(state) % 10 < 4) {
        for (int k = 0; k < 4; k++)
            refine(m, 2 * i + k % 2, 2 * j + k / 2, lev + 1, state);
        return;
    }
    if (m->i != NULL) {
        m->i[m->n] = i;
        m->j[m->n] = j;
        m->level[m->n] = lev;
    }
    m->n++;
}

static void build(mesh *m)
{
    uint64_t state = 42;
    m->n = 0;
    for (int j = 0; j < m->base; j++)
        for (int i = 0; i < m->base; i++)
            refine(m, i, j, 0, &state);
}

static void swap_int(int *a, int *b)
{
    int t = *a;
    *a = *b;
    *b = t;
}

static void shuffle(mesh *m)
{
    uint64_t state = 7;
    for (size_t k = m->n; k > 1; k--) {
        size_t r = (size_t)(rng(&state) % k);
        swap_int(&m->i[k - 1], &m->i[r]);
        swap_int(&m->j[k - 1], &m->j[r]);
        swap_int(&m->level[k - 1], &m->level[r]);
    }
}

/* Fine-grid coordinates of the four query points of cell c, clamped to the domain. */
typedef struct {
    int x0, y0, xl, xr, yb, yt;
} query;

static query make_query(const mesh *m, size_t c)
{
    int w = 1 << (m->levmax - m->level[c]), max = (m->base << m->levmax) - 1;
    int x = m->i[c] * w, y = m->j[c] * w;
    return (query){x, y, x > 0 ? x - 1 : 0, x + w <= max ? x + w : max,
                   y > 0 ? y - 1 : 0, y + w <= max ? y + w : max};
}

/* Perfect hash. Cells do not overlap, so no two iterations write the same bucket. */
static void perfect(const mesh *m, int *restrict hash, nbr *restrict out)
{
    size_t dim = (size_t)m->base << m->levmax;
#pragma omp parallel for default(none) shared(m, hash, dim) schedule(static)
    for (size_t c = 0; c < m->n; c++) {
        size_t w = (size_t)1 << (m->levmax - m->level[c]);
        size_t x = (size_t)m->i[c] * w, y = (size_t)m->j[c] * w;
        for (size_t yy = y; yy < y + w; yy++)
            for (size_t xx = x; xx < x + w; xx++)
                hash[yy * dim + xx] = (int)c;
    }
#pragma omp parallel for default(none) shared(m, hash, out, dim) schedule(static)
    for (size_t c = 0; c < m->n; c++) {
        query q = make_query(m, c);
        out[c].left = hash[(size_t)q.y0 * dim + (size_t)q.xl];
        out[c].right = hash[(size_t)q.y0 * dim + (size_t)q.xr];
        out[c].bottom = hash[(size_t)q.yb * dim + (size_t)q.x0];
        out[c].top = hash[(size_t)q.yt * dim + (size_t)q.x0];
    }
}

static uint64_t make_key(int x, int y)
{
    return (uint64_t)(uint32_t)y << 32 | (uint32_t)x;
}

/* Multiplicative (Fibonacci) hash: the high bits of the product pick one of 2^bits slots. */
static size_t slot_of(uint64_t key, int bits)
{
    return (size_t)((key * 0x9E3779B97F4A7C15u) >> (64 - bits));
}

/* Linear probing always finds a free slot, because the table is at most half full. */
static void insert(slot *t, int bits, uint64_t key, int cell)
{
    size_t mask = ((size_t)1 << bits) - 1, s = slot_of(key, bits);
    while (t[s].cell >= 0)
        s = (s + 1) & mask;
    t[s] = (slot){key, cell};
}

/* The cell covering fine-grid point (x, y), or -1. Tries the corner of the enclosing square at
 * each size; the first stored corner whose cell has that size covers the point. */
static int lookup(const slot *t, int bits, const mesh *m, int x, int y)
{
    size_t mask = ((size_t)1 << bits) - 1;
    for (int shift = 0; shift <= m->levmax; shift++) {
        uint64_t key = make_key(x >> shift << shift, y >> shift << shift);
        for (size_t s = slot_of(key, bits); t[s].cell >= 0; s = (s + 1) & mask) {
            if (t[s].key != key)
                continue;
            if (m->levmax - m->level[t[s].cell] == shift)
                return t[s].cell;
            break; /* another size starts at this corner: go on to the next level */
        }
    }
    return -1;
}

/* Compact hash. The inserts are serial here; a parallel version claims slots with an atomic
 * compare-and-swap on the key. The reads are independent and run in parallel. */
static void compact(const mesh *m, slot *t, int bits, nbr *out)
{
    size_t slots = (size_t)1 << bits;
    for (size_t s = 0; s < slots; s++)
        t[s] = (slot){0, -1};
    for (size_t c = 0; c < m->n; c++) {
        query q = make_query(m, c);
        insert(t, bits, make_key(q.x0, q.y0), (int)c);
    }
#pragma omp parallel for default(none) shared(m, t, bits, out) schedule(static)
    for (size_t c = 0; c < m->n; c++) {
        query q = make_query(m, c);
        out[c].left = lookup(t, bits, m, q.xl, q.y0);
        out[c].right = lookup(t, bits, m, q.xr, q.y0);
        out[c].bottom = lookup(t, bits, m, q.x0, q.yb);
        out[c].top = lookup(t, bits, m, q.x0, q.yt);
    }
}

/* O(N^2) reference. It compares cell edges and shares neither the hash nor make_query with the
 * versions it checks: a shared helper with a bug would give three equal wrong answers. */
static void brute(const mesh *m, nbr *out)
{
#pragma omp parallel for default(none) shared(m, out) schedule(static)
    for (size_t c = 0; c < m->n; c++) {
        int w = 1 << (m->levmax - m->level[c]), x = m->i[c] * w, y = m->j[c] * w;
        out[c] = (nbr){(int)c, (int)c, (int)c, (int)c}; /* stays so at a domain edge */
        for (size_t d = 0; d < m->n; d++) {
            int dw = 1 << (m->levmax - m->level[d]), dx = m->i[d] * dw, dy = m->j[d] * dw;
            int spans_y = dy <= y && y < dy + dw, spans_x = dx <= x && x < dx + dw;
            if (dx + dw == x && spans_y)
                out[c].left = (int)d;
            if (dx == x + w && spans_y)
                out[c].right = (int)d;
            if (dy + dw == y && spans_x)
                out[c].bottom = (int)d;
            if (dy == y + w && spans_x)
                out[c].top = (int)d;
        }
    }
}

static int parse_int(const char *s, int lo, int hi, int *out)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (*s < '0' || *s > '9' || errno != 0 || *end != '\0' || v < lo || v > hi)
        return -1;
    *out = (int)v;
    return 0;
}

int main(int argc, char *argv[])
{
    mesh m = {.base = 64, .levmax = 4};
    if (argc > 3 || (argc > 1 && parse_int(argv[1], 1, MAX_BASE, &m.base) != 0) ||
        (argc > 2 && parse_int(argv[2], 0, MAX_LEV, &m.levmax) != 0) ||
        m.base << m.levmax > 16384) {
        fprintf(stderr, "usage: %s [BASE 1..%d] [LEVMAX 0..%d], BASE * 2^LEVMAX <= 16384\n",
                argv[0], MAX_BASE, MAX_LEV);
        return 2;
    }
    build(&m); /* count, at most 2^28 cells: fits an int */
    size_t n = m.n, dim = (size_t)m.base << m.levmax;
    int bits = 1;
    while ((size_t)1 << bits < 2 * n)
        bits++;
    size_t perfect_bytes = dim * dim * sizeof(int);
    size_t compact_bytes = ((size_t)1 << bits) * sizeof(slot);

    int rc = 3;
    m.i = xmalloc(n * sizeof *m.i);
    m.j = xmalloc(n * sizeof *m.j);
    m.level = xmalloc(n * sizeof *m.level);
    nbr *a = xmalloc(n * sizeof *a), *b = xmalloc(n * sizeof *b);
    int *hash = xmalloc(perfect_bytes);
    slot *table = xmalloc(compact_bytes);
    if (m.i == NULL || m.j == NULL || m.level == NULL || a == NULL || b == NULL ||
        hash == NULL || table == NULL) {
        fprintf(stderr, "allocation failed for %zu cells\n", n);
        goto out;
    }
    build(&m);
    shuffle(&m);

    double t0 = now();
    perfect(&m, hash, a);
    double t1 = now();
    compact(&m, table, bits, b);
    double t2 = now();
    if (!(t1 >= t0) || !(t2 >= t1)) {
        fprintf(stderr, "clock_gettime failed\n");
        goto out;
    }
#ifdef HASH_BREAK
    b[n - 1].top = -1; /* test-only broken build */
#endif
    printf("cells %zu, finest grid %zu x %zu\n", n, dim, dim);
    printf("perfect hash: %.3f MB, %.3f ms\n", 1e-6 * (double)perfect_bytes, 1e3 * (t1 - t0));
    printf("compact hash: %.3f MB, %.3f ms\n", 1e-6 * (double)compact_bytes, 1e3 * (t2 - t1));
    rc = 1;
    if (memcmp(a, b, n * sizeof *a) != 0) {
        fprintf(stderr, "FAIL: perfect and compact hash differ\n");
        goto out;
    }
    if (n <= BRUTE_LIMIT) {
        brute(&m, b);
        if (memcmp(a, b, n * sizeof *a) != 0) {
            fprintf(stderr, "FAIL: hash and brute force differ\n");
            goto out;
        }
        printf("ok: both hashes match the brute-force search\n");
    } else {
        printf("ok: both hashes agree (too many cells for the brute-force check)\n");
    }
    rc = 0;
out:
    free(m.i);
    free(m.j);
    free(m.level);
    free(a);
    free(b);
    free(hash);
    free(table);
    return rc;
}
