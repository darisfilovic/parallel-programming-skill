/* Measure peak resident memory (RSS) portably, and show that malloc alone does not use it.
 *
 * - getrusage() ru_maxrss is in KiB on Linux but in bytes on macOS (whatever older man pages
 *   say). peak_rss_bytes() converts both to bytes.
 * - malloc of a large block only reserves address space; pages become resident when first
 *   written ("first touch"). RSS grows while the array is filled, not at the malloc call.
 * - On Linux /proc/self/status has VmRSS (current) and VmHWM (peak, "high water mark").
 *
 * Usage: peak_rss [MIB]   (default 256)
 * Exit status: 0 behaved as described, 1 an expectation failed, 2 bad argument, 3 out of
 * memory, a measurement failed or output could not be written.
 * Tested on Linux with glibc. The macOS branch follows the platform's documented behavior
 * but is untested here (no macOS runner in the default CI). */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>

/* Peak RSS of this process in bytes, or -1 on error. */
static long long peak_rss_bytes(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return -1;
#if defined(__APPLE__)
    return (long long)ru.ru_maxrss; /* bytes */
#else
    return (long long)ru.ru_maxrss * 1024LL; /* KiB on Linux and the BSDs */
#endif
}

#if defined(__linux__)
/* A "Name:   value kB" field of /proc/self/status in bytes, or -1. */
static long long status_field(const char *name) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long long kb = -1;
    size_t len = strlen(name);
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, name, len) == 0 && line[len] == ':') {
            if (sscanf(line + len + 1, "%lld", &kb) != 1) kb = -1;
            break;
        }
    }
    if (fclose(f) != 0) return -1;
    return kb < 0 ? -1 : kb * 1024LL;
}
#endif

static double mib(long long bytes) { return (double)bytes / (1024.0 * 1024.0); }

int main(int argc, char **argv) {
    long long n_mib = 256;
    if (argc > 2) {
        fprintf(stderr, "usage: %s [MIB]\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        char *end = NULL;
        errno = 0;
        n_mib = strtoll(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0' || n_mib < 16 || n_mib > 1048576) {
            fprintf(stderr, "MIB must be an integer from 16 to 1048576\n");
            return 2;
        }
    }
    /* On a 32-bit size_t the byte count could wrap around (S-002). */
    if ((unsigned long long)n_mib > SIZE_MAX / (1024 * 1024)) {
        fprintf(stderr, "MIB too large for this platform's size_t\n");
        return 2;
    }
    size_t size = (size_t)n_mib * 1024 * 1024;

    long long before = peak_rss_bytes();
    char *p = malloc(size);
    if (!p) {
        fprintf(stderr, "cannot allocate %lld MiB\n", n_mib);
        return 3;
    }
#ifdef PEAK_RSS_TOUCH_EARLY
    /* Test build only: touch every page before measuring, which must be detected. Volatile
     * stores, or the compiler deletes them as overwritten by the memset below. */
    for (size_t i = 0; i < size; i += 4096) ((volatile char *)p)[i] = 2;
#endif
    long long after_malloc = peak_rss_bytes();
#ifndef PEAK_RSS_NO_TOUCH
    memset(p, 1, size); /* first touch: every page becomes resident */
#endif
    long long after_touch = peak_rss_bytes();
    if (before < 0 || after_malloc < 0 || after_touch < 0) {
        fprintf(stderr, "getrusage failed\n");
        free(p);
        return 3;
    }
    /* Read the memory back so the compiler cannot drop the memset. */
    long long sum = 0;
    for (size_t i = 0; i < size; i += 4096) sum += p[i];

    printf("allocated %lld MiB\n", n_mib);
    printf("peak RSS growth after malloc %.1f MiB, after first touch %.1f MiB\n",
           mib(after_malloc - before), mib(after_touch - before));
    int ok = 1;
    if (after_malloc - before > (long long)size / 4) {
        fprintf(stderr, "unexpected: malloc alone made the memory resident\n");
        ok = 0;
    }
    if (after_touch - before < (long long)size * 9 / 10) {
        fprintf(stderr, "unexpected: touching every page did not raise the peak RSS\n");
        ok = 0;
    }
#if defined(__linux__)
    long long rss_used = status_field("VmRSS");
#ifndef PEAK_RSS_NO_FREE /* test build only: keep the block, which must be detected */
    free(p);
    p = NULL;
#endif
    /* glibc returns large blocks (mmap) to the system at free: current RSS drops, but the
     * high water mark keeps the peak. */
    long long rss_freed = status_field("VmRSS"), hwm = status_field("VmHWM");
    if (rss_used < 0 || rss_freed < 0 || hwm < 0) {
        fprintf(stderr, "cannot read /proc/self/status\n");
        return 3;
    }
    printf("VmRSS in use %.1f MiB, after free %.1f MiB, VmHWM %.1f MiB\n", mib(rss_used),
           mib(rss_freed), mib(hwm));
    /* The kernel syncs the RSS counters lazily, so allow VmHWM a little slack. */
    if (hwm < (long long)size * 9 / 10 || rss_used - rss_freed < (long long)size * 9 / 10) {
        fprintf(stderr, "unexpected: VmHWM below the block size or RSS not released by free\n");
        ok = 0;
    }
#endif
    free(p); /* NULL already, except on macOS and in the PEAK_RSS_NO_FREE test build */
    if (sum != (long long)(size / 4096)) {
        fprintf(stderr, "read-back mismatch\n");
        return 1;
    }
    if (fflush(stdout) != 0 || ferror(stdout)) return 3;
    return ok ? 0 : 1;
}
