/* Which variables does a team share? Measured, not assumed: every thread stores the address it
 * sees for a variable. One address for the whole team means shared, all different means private.
 *
 * No variable under test is written by two threads, so the program has no data race. The Fortran
 * half (scope_f.f90) reports through the same functions.
 *
 * Usage: scope. Needs at least 2 threads. Exit 0 ok, 1 a rule does not hold or was not measured, 2
 * usage or too few threads, 3 allocation failure. */
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_THREADS 64

void scope_fortran(void); /* scope_f.f90 */

static uintptr_t seen[MAX_THREADS];
static int failures;

/* Called by every thread of the team. The barrier keeps all stack frames alive until every address
 * is stored, so two private variables cannot reuse one address. */
void record(const void *p)
{
    seen[omp_get_thread_num()] = (uintptr_t)p;
#pragma omp barrier
}

/* Called by one thread after the region. A thread that recorded nothing fails the rule. */
void expect(const char *name, int want_shared, int team)
{
    int same = 0, unset = 0;
    for (int i = 0; i < team; i++) {
        unset += seen[i] == 0;
        for (int j = 0; j < i; j++)
            same += seen[i] == seen[j];
    }
    memset(seen, 0, sizeof seen); /* so the next rule cannot pass on these addresses */
    int all_same = same == team * (team - 1) / 2;
    const char *got = unset != 0    ? "not recorded"
                      : all_same    ? "shared"
                      : same == 0   ? "private"
                                    : "mixed";
    int ok = unset == 0 && (want_shared ? all_same : same == 0);
    printf("%-46s %s\n", name, got);
    if (!ok) {
        fprintf(stderr, "FAIL: %s is %s\n", name, got);
        failures++;
    }
}

static int per_thread;
#pragma omp threadprivate(per_thread)

/* Orphaned: called inside a parallel region, so no clause can change the scope of its variables. */
static void orphaned_automatic(void)
{
    int x;
    record(&x);
}

static void orphaned_static(void)
{
    static int x;
    record(&x);
}

static double *orphaned_block(void)
{
    double *block; /* a private pointer; copyprivate hands every thread the same address */
#pragma omp single copyprivate(block)
    block = malloc(100 * sizeof *block);
    return block;
}

static int regions(void)
{
    int team = 0;
#pragma omp parallel default(none) shared(team)
#pragma omp single
    team = omp_get_num_threads();
    if (team < 2) {
        fprintf(stderr, "needs at least 2 threads, got %d\n", team);
        return 0;
    }

    /* The defaults are the subject here, so these regions do not use default(none). Use
     * default(none) in real code: the compiler then rejects a variable you forgot. */
    int outer = 0;
#pragma omp parallel
    record(&outer);
    expect("C: declared before the region", 1, team);

#pragma omp parallel
    {
        int inner;
        record(&inner);
    }
    expect("C: declared inside the region", 0, team);

    /* The classic bug: only the index of the associated loop becomes private. The body does not
     * loop over j, because that would be a race. */
    int i, j = 0;
#pragma omp parallel for schedule(static, 1)
    for (i = 0; i < team; i++)
        seen[omp_get_thread_num()] = (uintptr_t)&j;
#ifdef SCOPE_BREAK
    expect("C: inner loop index declared before the region", 0, team); /* the wrong belief */
#else
    expect("C: inner loop index declared before the region", 1, team);
#endif

#pragma omp parallel for collapse(2) schedule(static, 1)
    for (i = 0; i < team; i++)
        for (j = 0; j < 1; j++)
            seen[omp_get_thread_num()] = (uintptr_t)&j;
    expect("C: the same index under collapse(2)", 0, team);

#pragma omp parallel
    record(&per_thread);
    expect("C: threadprivate", 0, team);
#pragma omp parallel
    orphaned_automatic();
    expect("C: automatic variable of a called function", 0, team);
#pragma omp parallel
    orphaned_static();
    expect("C: static variable of a called function", 1, team);

    int null_block = 0;
#pragma omp parallel default(none) reduction(|| : null_block)
    {
        double *block = orphaned_block();
        null_block = block == NULL;
        record(block);
#pragma omp single
        free(block);
    }
    if (null_block) {
        fprintf(stderr, "allocation failed\n");
        exit(3); /* outside the region, so no thread is left waiting */
    }
    expect("C: heap block passed on with copyprivate", 1, team);
    return team;
}

/* The values at the start and the end of a region. */
static void values(int team)
{
    int start = 7, last = -1, wrong = 0;
#pragma omp parallel for default(none) shared(team) firstprivate(start) lastprivate(last) \
    reduction(+ : wrong) schedule(static, 1)
    for (int i = 0; i < team; i++) {
        wrong += start != 7;
        last = 10 * i;
    }
    if (wrong != 0 || last != 10 * (team - 1)) {
        fprintf(stderr, "FAIL: firstprivate or lastprivate value\n");
        failures++;
    } else {
        puts("firstprivate starts with the outer value, lastprivate returns the last iteration's");
    }
}

int main(int argc, char *argv[])
{
    if (argc > 1) {
        fprintf(stderr, "usage: %s (no arguments)\n", argv[0]);
        return 2;
    }
    omp_set_dynamic(0);
    if (omp_get_max_threads() > MAX_THREADS)
        omp_set_num_threads(MAX_THREADS);
    int team = regions();
    if (team == 0)
        return 2;
#ifdef SCOPE_BREAK
    for (int i = 0; i < 4; i++)
        seen[i] = i < 2 ? 1 : (uintptr_t)i; /* two threads share an address, two do not */
    expect("test: partly shared", 0, 4);
#endif
    values(team);
    scope_fortran();
    if (failures != 0)
        return 1;
    printf("ok: every rule holds for %d threads\n", team);
    return 0;
}
