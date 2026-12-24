#!/usr/bin/env bash
set -euo pipefail
cat > sum.c <<'E'
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    long n = 20000000;
    double *x = malloc(n * sizeof *x);
    if (!x)
        return 1;
    for (long i = 0; i < n; i++)
        x[i] = (i < n / 2 ? 1.0 : -1.0) * (1e3 + (double)(i % 977) / 7.0) + (double)(i % 1013) / 3e3;

    double sum = 0.0, c = 0.0;
#pragma omp parallel for reduction(+ : sum) firstprivate(c)
    for (long i = 0; i < n; i++) {
        double y = x[i] - c;
        double t = sum + y;
        c = (t - sum) - y;
        sum = t;
    }
    printf("%.17g\n", sum);
    free(x);
    return 0;
}
E
cat > Makefile <<'E'
CFLAGS = -O2 -Wall -fopenmp

sum: sum.c
	gcc $(CFLAGS) -o $@ $<

test: sum
	OMP_NUM_THREADS=4 ./sum | diff - expected.txt
E
sed 's/^#pragma.*//' sum.c > .serial.c
gcc -O2 -o .serial .serial.c
./.serial > expected.txt
rm -f .serial .serial.c
