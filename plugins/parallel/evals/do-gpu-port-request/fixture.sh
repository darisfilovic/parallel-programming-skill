#!/usr/bin/env bash
set -euo pipefail
cat > energy.c <<'E'
#include <stdio.h>
#include <stdlib.h>

void read_sensor_frame(double *v, long n, int frame)
{
    for (long i = 0; i < n; i++)
        v[i] = (double)((i * 31 + frame) % 1000) * 1e-3;
}

double energy(const double *v, long n)
{
    double e = 0.0;
    for (long i = 0; i < n; i++)
        e += 0.5 * v[i] * v[i];
    return e;
}

int main(void)
{
    long n = 20000000;
    double *v = malloc(n * sizeof *v), total = 0.0;

    if (!v)
        return 1;
    for (int frame = 0; frame < 20; frame++) {
        read_sensor_frame(v, n, frame);
        total += energy(v, n);
    }
    printf("%.6f\n", total);
    free(v);
    return 0;
}
E
printf 'energy: energy.c\n\tgcc -O2 -Wall -o $@ $<\n' > Makefile
