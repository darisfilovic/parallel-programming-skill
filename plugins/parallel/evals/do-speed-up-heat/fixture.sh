#!/usr/bin/env bash
set -euo pipefail
cat > heat.c <<'E'
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static double **grid(int n)
{
    double **g = malloc(n * sizeof *g);
    for (int i = 0; i < n; i++)
        g[i] = calloc(n, sizeof **g);
    return g;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 2000;
    int steps = argc > 2 ? atoi(argv[2]) : 100;
    double **t = grid(n), **tnew = grid(n);
    double diff = 0.0, total = 0.0;

    for (int i = 0; i < n; i++)
        t[i][0] = tnew[i][0] = 100.0;

    for (int s = 0; s < steps; s++) {
        diff = 0.0;
        for (int j = 1; j < n - 1; j++)
            for (int i = 1; i < n - 1; i++) {
                tnew[i][j] = 0.25 * (t[i - 1][j] + t[i + 1][j] + t[i][j - 1] + t[i][j + 1]);
                diff = fmax(diff, fabs(tnew[i][j] - t[i][j]));
            }
        for (int j = 1; j < n - 1; j++)
            for (int i = 1; i < n - 1; i++)
                t[i][j] = tnew[i][j];
    }

    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            total += t[i][j];
    printf("diff %.12e total %.12e\n", diff, total);
    return 0;
}
E
cat > Makefile <<'E'
CC = gcc
CFLAGS = -Wall

heat: heat.c
	$(CC) $(CFLAGS) -o $@ $< -lm

clean:
	rm -f heat
E
