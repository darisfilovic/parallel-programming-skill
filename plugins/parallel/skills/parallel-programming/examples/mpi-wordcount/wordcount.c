/* MapReduce with plain MPI: count the words of many files.
 *
 *   map      every rank reads an equal share of the BYTES (not of the files, whose sizes differ)
 *   combine  it adds up its own words in a hash table, so it sends each word at most once
 *   shuffle  MPI_Alltoallv sends every word to the rank that owns its hash value
 *   reduce   the owner adds the partial counts; no rank ever holds all words
 *
 * With --root all words go to rank 0 instead: the simple version, which stops scaling there.
 * A word is a run of ASCII letters, in lower case. It belongs to the share in which it starts.
 * Special files that report size 0, such as those in /proc, count as empty.
 * Every rank must see the files under the same path, and all ranks must have the same byte order.
 *
 * Usage: mpiexec -n P wordcount [--root] TOP FILE...
 * Prints the totals and the TOP most frequent words; times and balance go to stderr.
 * Exit 0 ok, 1 words lost, 2 usage or input, 3 (MPI_Abort) a rank failed. */
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <limits.h>
#include <mpi.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef MAX_MESSAGE
#define MAX_MESSAGE INT_MAX /* the counts of MPI_Alltoallv are int; a test uses a small limit */
#endif
#ifndef CHUNK
#define CHUNK (1 << 20) /* bytes per fread; a test uses 7, so that words cross the border */
#endif
#define HEADER (2 * sizeof(uint64_t)) /* a record is: count, length, letters */

typedef struct {
    uint64_t hash, count; /* count 0: free slot */
    size_t offset, len;   /* the word in table.text */
} entry;

typedef struct {
    entry *slot;
    size_t slots, used; /* slots is a power of two */
    char *text;
    size_t text_len, text_cap;
} table;

static _Noreturn void die(const char *what, const char *detail)
{
    fprintf(stderr, "wordcount: %s %s\n", what, detail);
    MPI_Abort(MPI_COMM_WORLD, 3);
    abort(); /* not reached */
}

static void *check(void *p)
{
    if (p == NULL)
        die("out of", "memory");
    return p;
}

/* FNV-1a with a final mix, so that both the high and the low bits are usable. */
static uint64_t hash_word(const char *word, size_t len)
{
    uint64_t h = 14695981039346656037u;
    for (size_t i = 0; i < len; i++)
        h = (h ^ (unsigned char)word[i]) * 1099511628211u;
    h = (h ^ (h >> 33)) * 0xff51afd7ed558ccdu;
    return h ^ (h >> 33);
}

/* The rank comes from the high bits, the slot in the table from the low bits. With the same bits
 * for both, all words of one owner would crowd into a part of its table. */
static int destination(uint64_t hash, bool to_root, int nranks)
{
    if (to_root)
        return 0;
#if defined WC_BREAK && WC_BREAK == 2
    int rank; /* test-only: the ranks disagree about the owner */
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    hash += (uint64_t)rank << 32;
#endif
    return (int)((hash >> 32) % (uint64_t)nranks);
}

static table table_new(void)
{
    table t = {.slots = 1024, .text_cap = 4096};
    t.slot = check(calloc(t.slots, sizeof *t.slot));
    t.text = check(malloc(t.text_cap));
    return t;
}

static void table_free(table *t)
{
    free(t->slot);
    free(t->text);
    *t = (table){0};
}

static void table_grow(table *t)
{
    size_t slots = 2 * t->slots;
    entry *slot = check(calloc(slots, sizeof *slot));
    for (size_t i = 0; i < t->slots; i++) {
        if (t->slot[i].count == 0)
            continue;
        size_t j = t->slot[i].hash & (slots - 1);
        while (slot[j].count != 0)
            j = (j + 1) & (slots - 1);
        slot[j] = t->slot[i];
    }
    free(t->slot);
    t->slot = slot;
    t->slots = slots;
}

static void table_add(table *t, const char *word, size_t len, uint64_t count)
{
    uint64_t h = hash_word(word, len);
    size_t i = h & (t->slots - 1);
    for (; t->slot[i].count != 0; i = (i + 1) & (t->slots - 1)) {
        entry *e = &t->slot[i];
        if (e->hash == h && e->len == len && memcmp(t->text + e->offset, word, len) == 0) {
            e->count += count;
            return;
        }
    }
    if (t->text_cap - t->text_len < len) {
        size_t cap = 2 * t->text_cap + len;
        char *text = check(realloc(t->text, cap));
        t->text = text;
        t->text_cap = cap;
    }
    memcpy(t->text + t->text_len, word, len);
    t->slot[i] = (entry){.hash = h, .count = count, .offset = t->text_len, .len = len};
    t->text_len += len;
    if (++t->used > t->slots / 2)
        table_grow(t);
}

static uint64_t table_total(const table *t)
{
    uint64_t sum = 0;
    for (size_t i = 0; i < t->slots; i++)
        sum += t->slot[i].count;
    return sum;
}

/* Lower-case letter, or 0. isalpha() depends on the locale and is undefined for negative chars. */
static char letter(char c)
{
    if (c >= 'a' && c <= 'z')
        return c;
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : '\0';
}

/* Map: add the words that start in bytes [lo, hi) of the file. The last one may end after hi.
 * Returns the number of words. */
static uint64_t map_part(table *t, const char *name, int64_t lo, int64_t hi, char *chunk)
{
    FILE *f = fopen(name, "rb");
    if (f == NULL)
        die("cannot open", name);
    int64_t pos = lo > 0 ? lo - 1 : 0; /* one byte earlier: does a word cross the start? */
    bool foreign = lo > 0;             /* in a word that started before lo */
#if defined WC_BREAK && WC_BREAK == 1
    pos = lo; /* test-only: count the rest of a cut word as a word of its own */
    foreign = false;
#endif
    if (fseeko(f, (off_t)pos, SEEK_SET) != 0)
        die("cannot seek in", name);

    char *word = NULL;
    size_t len = 0, cap = 0;
    uint64_t words = 0;
    bool done = false;
    while (!done) {
        size_t got = fread(chunk, 1, CHUNK, f);
        if (got == 0) {
            if (ferror(f) || pos < hi) /* the second: the file became shorter */
                die("cannot read", name);
            break;
        }
        for (size_t i = 0; i < got && !done; i++, pos++) {
            char c = letter(chunk[i]);
            if (c == '\0') {
                foreign = false;
                if (len > 0) {
                    table_add(t, word, len, 1);
                    words++;
                    len = 0;
                }
            } else if (!foreign) {
                if (len == cap) {
                    cap = 2 * cap + 64;
                    char *longer = check(realloc(word, cap));
                    word = longer;
                }
                word[len++] = c;
            }
            done = len == 0 && pos + 1 >= hi;
        }
    }
    if (len > 0) { /* the file ends with a letter */
        table_add(t, word, len, 1);
        words++;
    }
    free(word);
    fclose(f);
    return words;
}

/* Shuffle and reduce: send every entry to its owner (or to rank 0) and add up what arrives.
 * Frees the input. Stores the number of bytes that this rank sent. */
static table exchange(table *t, bool to_root, size_t *sent)
{
    int nranks;
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);
    size_t p = (size_t)nranks, total = 0;
    size_t *fill = check(calloc(p, sizeof *fill));
    int *counts = check(calloc(4 * p, sizeof *counts));
    int *displs = counts + p, *rcounts = displs + p, *rdispls = rcounts + p;

    for (size_t i = 0; i < t->slots; i++)
        if (t->slot[i].count != 0) {
            size_t bytes = HEADER + t->slot[i].len;
            fill[destination(t->slot[i].hash, to_root, nranks)] += bytes;
            total += bytes;
        }
    /* Without this check the int counts wrap around. MPI 4 has MPI_Alltoallv_c for more. */
    if (total > MAX_MESSAGE)
        die("too much data to send from one rank:", "use more ranks or MPI_Alltoallv_c");
    for (size_t r = 0, sum = 0; r < p; r++) {
        counts[r] = (int)fill[r];
        displs[r] = (int)sum;
        fill[r] = sum;
        sum += (size_t)counts[r];
    }
    char *out = check(malloc(total + 1));
    for (size_t i = 0; i < t->slots; i++) {
        const entry *e = &t->slot[i];
        if (e->count == 0)
            continue;
        size_t *at = &fill[destination(e->hash, to_root, nranks)];
        uint64_t header[2] = {e->count, e->len};
        memcpy(out + *at, header, HEADER); /* not aligned, so no pointer cast */
        memcpy(out + *at + HEADER, t->text + e->offset, e->len);
        *at += HEADER + e->len;
    }
    table_free(t);

    MPI_Alltoall(counts, 1, MPI_INT, rcounts, 1, MPI_INT, MPI_COMM_WORLD);
    size_t arriving = 0;
    for (size_t r = 0; r < p; r++) {
        if (arriving + (size_t)rcounts[r] > MAX_MESSAGE)
            die("too much data arrives at one rank:",
                to_root ? "drop --root, use a smaller TOP or MPI_Alltoallv_c"
                        : "use more ranks or MPI_Alltoallv_c");
        rdispls[r] = (int)arriving;
        arriving += (size_t)rcounts[r];
    }
    char *in = check(malloc(arriving + 1));
    MPI_Alltoallv(out, counts, displs, MPI_BYTE, in, rcounts, rdispls, MPI_BYTE, MPI_COMM_WORLD);
    free(out);

    table result = table_new();
    for (size_t at = 0; at < arriving;) {
        uint64_t header[2];
        memcpy(header, in + at, HEADER);
#if defined WC_BREAK && WC_BREAK == 3
        if (at == 0) { /* test-only: lose the first record */
            at += HEADER + (size_t)header[1];
            continue;
        }
#endif
        table_add(&result, in + at + HEADER, (size_t)header[1], header[0]);
        at += HEADER + (size_t)header[1];
    }
    *sent = total;
    free(in);
    free(counts);
    free(fill);
    return result;
}

typedef struct {
    uint64_t count;
    const char *word;
    size_t len;
} item;

/* Most frequent first; equal counts in alphabetical order, so that the output never changes. */
static int by_count(const void *a, const void *b)
{
    const item *x = a, *y = b;
    if (x->count != y->count)
        return x->count > y->count ? -1 : 1;
    int c = memcmp(x->word, y->word, x->len < y->len ? x->len : y->len);
    return c != 0 ? c : (x->len > y->len) - (x->len < y->len);
}

static item *sorted(const table *t)
{
    item *list = check(malloc((t->used + 1) * sizeof *list));
    size_t n = 0;
    for (size_t i = 0; i < t->slots; i++) {
        const entry *e = &t->slot[i];
        if (e->count != 0)
            list[n++] = (item){e->count, t->text + e->offset, e->len};
    }
    qsort(list, n, sizeof *list, by_count);
    return list;
}

/* The owners hold complete counts, so the global top k is among the k best words of every rank.
 * That is wrong before the shuffle, when the counts are still partial. */
static bool print_top(const table *t, size_t k, uint64_t words, uint64_t unique)
{
    int rank;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    table best = table_new();
    item *list = sorted(t);
    for (size_t i = 0; i < t->used && i < k; i++)
        table_add(&best, list[i].word, list[i].len, list[i].count);
    free(list);
    size_t sent;
    table all = exchange(&best, true, &sent);
    bool ok = true;
    if (rank == 0) {
        printf("words %llu unique %llu\n", (unsigned long long)words, (unsigned long long)unique);
        list = sorted(&all);
        for (size_t i = 0; i < all.used && i < k; i++) {
            printf("%llu ", (unsigned long long)list[i].count);
            fwrite(list[i].word, 1, list[i].len, stdout);
            putchar('\n');
        }
        free(list);
        ok = fflush(stdout) == 0 && !ferror(stdout);
    }
    table_free(&all);
    return ok;
}

static bool file_sizes(int n, char *names[], int64_t *size)
{
    for (int i = 0; i < n; i++) {
        struct stat s;
        if (stat(names[i], &s) != 0 || !S_ISREG(s.st_mode)) {
            fprintf(stderr, "wordcount: not a regular file: %s\n", names[i]);
            return false;
        }
        size[i] = s.st_size;
    }
    return true;
}

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int rank, nranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    bool to_root = argc > 1 && strcmp(argv[1], "--root") == 0;
    int first = to_root ? 3 : 2, nfiles = argc - first;
    char *end = NULL;
    errno = 0;
    long top = nfiles > 0 ? strtol(argv[first - 1], &end, 10) : -1;
    if (nfiles < 1 || errno != 0 || end == argv[first - 1] || *end != '\0' || top < 0) {
        if (rank == 0)
            fprintf(stderr, "usage: wordcount [--root] TOP FILE...\n");
        MPI_Finalize();
        return 2;
    }
    char **names = argv + first;

    /* Only rank 0 looks at the sizes, so that all ranks split the same numbers. */
    int64_t *size = check(calloc((size_t)nfiles, sizeof *size));
    int ok = rank != 0 || file_sizes(nfiles, names, size);
    MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (!ok) {
        free(size);
        MPI_Finalize();
        return 2;
    }
    MPI_Bcast(size, nfiles, MPI_INT64_T, 0, MPI_COMM_WORLD);

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();
    int64_t bytes = 0;
    for (int i = 0; i < nfiles; i++)
        bytes += size[i];
    int64_t base = bytes / nranks, rest = bytes % nranks;
    int64_t lo = rank * base + (rank < rest ? rank : rest);
    int64_t hi = lo + base + (rank < rest);

    char *chunk = check(malloc(CHUNK));
    table local = table_new();
    uint64_t mapped = 0;
    int64_t start = 0; /* of this file, when all files are laid end to end */
    for (int i = 0; i < nfiles; i++) {
        int64_t a = lo > start ? lo - start : 0;
        int64_t b = hi - start < size[i] ? hi - start : size[i];
        if (a < b)
            mapped += map_part(&local, names[i], a, b, chunk);
        start += size[i];
    }
    free(chunk);
    free(size);
    double t1 = MPI_Wtime();
    MPI_Barrier(MPI_COMM_WORLD); /* only for the times: keeps waiting out of the shuffle */
    double t2 = MPI_Wtime();
    size_t sent;
    table mine = exchange(&local, to_root, &sent);
    double t3 = MPI_Wtime();

    /* Every word that was mapped must arrive exactly once. */
    uint64_t part[3] = {table_total(&mine), mine.used, mapped}, total[3];
    MPI_Allreduce(part, total, 3, MPI_UINT64_T, MPI_SUM, MPI_COMM_WORLD);
    if (total[0] != total[2]) {
        if (rank == 0)
            fprintf(stderr, "FAIL: words lost in the shuffle\n");
        table_free(&mine);
        MPI_Finalize();
        return 1;
    }
    double one[4] = {t1 - t0, t3 - t2, (double)mine.used, (double)sent}, most[4], sum[4];
    MPI_Reduce(one, most, 4, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(one, sum, 4, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    if (!print_top(&mine, (size_t)top, total[0], total[1]))
        die("cannot write", "the output");
    if (rank == 0)
        fprintf(stderr,
                "ranks %d: map max %.3f s, mean %.3f s; shuffle and reduce max %.3f s; "
                "sent %.1f MB; words on one rank max %.0f, mean %.0f\n",
                nranks, most[0], sum[0] / nranks, most[1], sum[3] / 1e6, most[2], sum[2] / nranks);
    table_free(&mine);
    MPI_Finalize();
    return 0;
}
