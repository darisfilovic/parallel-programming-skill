/* numcmp FILE_A FILE_B REL_TOL ABS_TOL
 * Compares the numbers in two text files pair by pair. Words are split at whitespace and
 * at = , ; ( ), so "mass=2.0e3," yields 2.0e3. Words that do not start like a number are
 * skipped; a word that starts like a number but has trailing text ("2.0e3x") is an error. A pair matches when |a - b| <= ABS_TOL or |a - b| <= REL_TOL * max(|a|, |b|).
 * Exit 0: all pairs match. Exit 1: a value differs beyond the tolerance.
 * Exit 2: usage or I/O error, a file without numbers, or a NaN, Inf or overflowing number.
 * Exit 3: the files hold different counts of numbers.
 * Distinct codes let a test that expects a mismatch accept only a real value mismatch. */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXNUM 4096

static int read_numbers(const char *path, double *v, int *n) {
    FILE *f = fopen(path, "r");
    if (!f) {
        perror(path);
        return -1;
    }
    char word[256];
    *n = 0;
    while (fscanf(f, "%255s", word) == 1) {
        for (char *tok = strtok(word, "=,;()"); tok; tok = strtok(NULL, "=,;()")) {
            char *end;
            errno = 0;
            double x = strtod(tok, &end);
            if (end == tok) continue; /* not a number */
            if (*end != '\0' || !isfinite(x) || (errno == ERANGE && fabs(x) == HUGE_VAL)) {
                fprintf(stderr, "%s: not a clean finite number: %s\n", path, tok);
                fclose(f);
                return -1;
            }
            if (*n == MAXNUM) {
                fprintf(stderr, "%s: more than %d numbers\n", path, MAXNUM);
                fclose(f);
                return -1;
            }
            v[(*n)++] = x;
        }
    }
    int bad = ferror(f);
    fclose(f);
    if (bad) {
        fprintf(stderr, "%s: read error\n", path);
        return -1;
    }
    return 0;
}

static int parse_tol(const char *s, double *tol) {
    char *end;
    errno = 0;
    *tol = strtod(s, &end);
    return (end != s && *end == '\0' && errno == 0 && *tol >= 0.0 && isfinite(*tol)) ? 0 : -1;
}

int main(int argc, char **argv) {
    static double a[MAXNUM], b[MAXNUM];
    int na, nb;
    double rtol, atol;
    if (argc != 5 || parse_tol(argv[3], &rtol) || parse_tol(argv[4], &atol)) {
        fprintf(stderr, "usage: %s FILE_A FILE_B REL_TOL ABS_TOL\n", argv[0]);
        return 2;
    }
    if (read_numbers(argv[1], a, &na) || read_numbers(argv[2], b, &nb)) return 2;
    if (na == 0 || nb == 0) {
        fprintf(stderr, "%s: no numbers found\n", na == 0 ? argv[1] : argv[2]);
        return 2;
    }
    if (na != nb) {
        fprintf(stderr, "count differs: %d vs %d numbers\n", na, nb);
        return 3;
    }
    int fail = 0;
    for (int i = 0; i < na; i++) {
        double d = fabs(a[i] - b[i]), scale = fmax(fabs(a[i]), fabs(b[i]));
        if (d > atol && d > rtol * scale) {
            fprintf(stderr, "number %d: %.17g vs %.17g (rel diff %.3g)\n", i + 1, a[i], b[i],
                    scale > 0 ? d / scale : d);
            fail = 1;
        }
    }
    return fail;
}
