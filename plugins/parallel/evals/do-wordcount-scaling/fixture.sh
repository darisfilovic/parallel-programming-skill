#!/usr/bin/env bash
set -euo pipefail
cat > count.c <<'E'
#include <ctype.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOTS 4194304

typedef struct {
    char word[32];
    int count;
} pair;

static pair *table;
static int used;

static void add(const char *word, int count)
{
    unsigned h = 5381;
    for (const char *c = word; *c; c++)
        h = h * 33 + (unsigned char)*c;
    h %= SLOTS;
    while (table[h].count && strcmp(table[h].word, word) != 0)
        h = (h + 1) % SLOTS;
    if (!table[h].count) {
        strcpy(table[h].word, word);
        used++;
    }
    table[h].count += count;
}

static void read_file(const char *name)
{
    FILE *f = fopen(name, "r");
    if (!f)
        return;
    char word[32];
    int len = 0, c;
    while ((c = fgetc(f)) != EOF) {
        if (isalpha(c) && len < 31) {
            word[len++] = (char)tolower(c);
        } else if (len > 0) {
            word[len] = 0;
            add(word, 1);
            len = 0;
        }
    }
    if (len > 0) {
        word[len] = 0;
        add(word, 1);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    int rank, size;
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    table = calloc(SLOTS, sizeof *table);

    double start = MPI_Wtime();
    int files = argc - 1, share = (files + size - 1) / size;
    for (int i = rank * share; i < (rank + 1) * share && i < files; i++)
        read_file(argv[i + 1]);

    pair *mine = malloc((used + 1) * sizeof *mine), *all = NULL;
    int n = 0, total = 0, bytes, *counts = NULL, *displs = NULL;
    for (int i = 0; i < SLOTS; i++)
        if (table[i].count)
            mine[n++] = table[i];
    bytes = n * (int)sizeof(pair);
    if (rank == 0) {
        counts = malloc(size * sizeof *counts);
        displs = malloc(size * sizeof *displs);
    }
    MPI_Gather(&bytes, 1, MPI_INT, counts, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank == 0) {
        for (int r = 0; r < size; r++) {
            displs[r] = total;
            total += counts[r];
        }
        all = malloc(total + 1);
    }
    MPI_Gatherv(mine, bytes, MPI_BYTE, all, counts, displs, MPI_BYTE, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        memset(table, 0, SLOTS * sizeof *table);
        used = 0;
        for (int i = 0; i < total / (int)sizeof(pair); i++)
            add(all[i].word, all[i].count);
        long words = 0;
        for (int i = 0; i < SLOTS; i++)
            words += table[i].count;
        printf("words %ld different %d\n", words, used);
        for (int k = 0; k < 10; k++) {
            int best = 0;
            for (int i = 1; i < SLOTS; i++)
                if (table[i].count > table[best].count)
                    best = i;
            printf("%s %d\n", table[best].word, table[best].count);
            table[best].count = 0;
        }
        fprintf(stderr, "time %.3f s with %d ranks\n", MPI_Wtime() - start, size);
    }
    MPI_Finalize();
    return 0;
}
E
cat > Makefile <<'E'
count: count.c
	mpicc -O2 -Wall -o $@ $<

# One large file and many small ones, about 15 MB, with many rare words.
data:
	mkdir -p data
	awk 'function name(n, w) { do { w = w sprintf("%c", 97 + n % 26); n = int(n / 26) } while (n > 0); \
	    return w } \
	  BEGIN { x = 7; for (i = 0; i < 4000000; i++) { x = (x * 16807) % 2147483647; \
	    f = "data/" (i < 2400000 ? 0 : 1 + i % 40) ".txt"; \
	    printf "%s%s", name(i % 2 ? int(500 / (1 + x % 500)) : x % 1500000), \
	      i % 12 ? " " : "\n" > f } }'
.PHONY: data
E
cat > README.md <<'E'
# count

Counts the words in text files.

    make && make data
    mpirun -n 4 ./count data/*.txt
E
