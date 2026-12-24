#!/usr/bin/env bash
set -euo pipefail
cat > hist.c <<'E'
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define BINS 64

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 1000000;
    unsigned seed = argc > 2 ? (unsigned)atoi(argv[2]) : 1;
    double *x = malloc(n * sizeof *x);
    int count[BINS] = {0};

    srand(seed);
    for (int i = 0; i < n; i++)
        x[i] = rand() / (RAND_MAX + 1.0);

    clock_t start = clock();
#pragma omp parallel for
    for (int i = 0; i < n; i++) {
        int b = (int)(x[i] * BINS);
        count[b]++;
    }
    double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;

    for (int b = 0; b < BINS; b++)
        printf("%d %d\n", b, count[b]);
    fprintf(stderr, "time %.6f s with %d threads\n", seconds, omp_get_max_threads());
    free(x);
    return 0;
}
E
cat > Makefile <<'E'
hist: hist.c
	gcc -O2 -Wall -fopenmp -o $@ $<
E
cat > README.md <<'E'
# hist

Counts random numbers in 64 equal bins.

Usage: `./hist [n] [seed]`
E
