/* A long run that survives a time limit: on SIGUSR1 it writes a checkpoint and exits with 75.
 * Usage: app STEPS CHECKPOINT_FILE [MILLISECONDS_PER_STEP]
 * Exit status: 0 finished, 75 stopped early with a valid checkpoint, anything else is an error. */
#include <errno.h>
#include <limits.h>
#include <mpi.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

enum { CELLS = 1000, STOPPED = 75 };
static const uint64_t MAGIC = 0x31544b5043ULL; /* "CPKT1" */

static volatile sig_atomic_t stop_requested;
static void on_signal(int sig)
{
    (void)sig;
    stop_requested = 1; /* nothing else is safe in a signal handler */
}

typedef struct {
    uint64_t magic;
    int64_t step, cells, ranks;
    uint64_t sum;
} header_t;

/* FNV-1a: enough to notice a damaged file, no protection against a forged one. */
static uint64_t checksum(const void *data, size_t bytes)
{
    const unsigned char *p = data;
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < bytes; i++)
        h = (h ^ p[i]) * 0x100000001b3ULL;
    return h;
}

static void die(const char *what)
{
    perror(what);
    MPI_Abort(MPI_COMM_WORLD, 1);
}

static void temporary_name(char *tmp, size_t bytes, const char *path)
{
    int n = snprintf(tmp, bytes, "%s.tmp", path);
    if (n < 0 || (size_t)n >= bytes) {
        errno = ENAMETOOLONG;
        die(path);
    }
}

/* Called before the first step: a wrong path must not show only when the time is used up. */
static void check_writable(const char *path)
{
    char tmp[PATH_MAX];
    temporary_name(tmp, sizeof tmp, path);
    FILE *f = fopen(tmp, "wb");
    if (!f || fclose(f) || remove(tmp))
        die("cannot write a checkpoint");
}

/* Rank 0 writes a new file and renames it, so a crash leaves the old checkpoint intact. */
static void save(const char *path, int64_t step, const double *mine, int rank, int size)
{
    double *all = NULL;
    if (rank == 0 && !(all = malloc((size_t)size * CELLS * sizeof *all)))
        die("malloc");
    MPI_Gather(mine, CELLS, MPI_DOUBLE, all, CELLS, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    if (rank == 0) {
        char tmp[PATH_MAX];
        temporary_name(tmp, sizeof tmp, path);
        header_t h = {MAGIC, step, CELLS, size, checksum(all, (size_t)size * CELLS * sizeof *all)};
        FILE *f = fopen(tmp, "wb");
        if (!f || fwrite(&h, sizeof h, 1, f) != 1 ||
            fwrite(all, sizeof *all, (size_t)size * CELLS, f) != (size_t)size * CELLS ||
            fflush(f) || fsync(fileno(f)) || fclose(f) || rename(tmp, path))
            die("checkpoint");
        free(all);
    }
    MPI_Barrier(MPI_COMM_WORLD);
}

/* Returns the step to continue from, 0 without a checkpoint. A damaged file is an error. */
static int64_t restore(const char *path, double *mine, int rank, int size)
{
    int64_t step = 0;
    double *all = NULL;
    if (rank == 0) {
        FILE *f = fopen(path, "rb");
        if (!f && errno != ENOENT)
            die(path);
        if (f) {
            header_t h;
            size_t n = (size_t)size * CELLS;
            if (!(all = malloc(n * sizeof *all)))
                die("malloc");
            if (fread(&h, sizeof h, 1, f) != 1 || h.magic != MAGIC || h.cells != CELLS ||
                h.ranks != size || h.step < 1 || fread(all, sizeof *all, n, f) != n || fgetc(f) != EOF ||
                h.sum != checksum(all, n * sizeof *all)) {
                fprintf(stderr, "FAIL: %s is damaged or from another configuration\n", path);
                MPI_Abort(MPI_COMM_WORLD, 1);
            }
            fclose(f);
            step = h.step;
        }
    }
    MPI_Bcast(&step, 1, MPI_INT64_T, 0, MPI_COMM_WORLD);
    if (step)
        MPI_Scatter(all, CELLS, MPI_DOUBLE, mine, CELLS, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    free(all);
    return step;
}

/* -1 for anything but a whole number from 0 up. */
static long parse(const char *s)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    return errno || end == s || *end || v < 0 ? -1 : v;
}

int main(int argc, char **argv)
{
    /* A signal during MPI_Init waits until the handler is there. One that comes even earlier, while the
     * launcher starts the ranks, still ends the job. */
    sigset_t usr1;
    sigemptyset(&usr1);
    sigaddset(&usr1, SIGUSR1);
    sigprocmask(SIG_BLOCK, &usr1, NULL);
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    long steps = argc >= 3 && argc <= 4 ? parse(argv[1]) : 0;
    long pause_ms = argc == 4 ? parse(argv[3]) : 0;
    if (steps < 1 || pause_ms < 0) {
        if (rank == 0)
            fprintf(stderr, "usage: app STEPS CHECKPOINT_FILE [MILLISECONDS_PER_STEP]\n");
        MPI_Finalize();
        return 2;
    }
    struct sigaction action = {.sa_handler = on_signal, .sa_flags = SA_RESTART};
    sigaction(SIGUSR1, &action, NULL);
    sigprocmask(SIG_UNBLOCK, &usr1, NULL);

    double x[CELLS];
    for (int i = 0; i < CELLS; i++)
        x[i] = (rank * CELLS + i + 1.0) / (size * CELLS + 1.0);
    int64_t step = restore(argv[2], x, rank, size);
    if (step > steps) {
        if (rank == 0)
            fprintf(stderr, "FAIL: the checkpoint is at step %lld, after the last step\n", (long long)step);
        MPI_Finalize();
        return 1;
    }
    if (rank == 0) {
        check_writable(argv[2]);
        printf("start at step %lld\n", (long long)step), fflush(stdout);
    }

    int stop = 0;
    while (step < steps && !stop) {
        for (int i = 0; i < CELLS; i++)
            x[i] = 3.9 * x[i] * (1.0 - x[i]); /* chaotic: one lost or repeated step shows */
        if (pause_ms) {
            struct timespec t = {pause_ms / 1000, pause_ms % 1000 * 1000000};
            nanosleep(&t, NULL);
        }
        step++;
        /* The ranks get the signal at different steps, or only some get it: agree on it. */
        int mine = stop_requested;
        MPI_Allreduce(&mine, &stop, 1, MPI_INT, MPI_LOR, MPI_COMM_WORLD);
    }
    save(argv[2], step, x, rank, size);

    double sum = 0.0, total;
    for (int i = 0; i < CELLS; i++)
        sum += x[i];
    MPI_Reduce(&sum, &total, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0)
        printf(step < steps ? "stopped at step %lld, sum %.17g\n" : "finished step %lld, sum %.17g\n",
               (long long)step, total);
    MPI_Finalize();
    return step < steps ? STOPPED : 0;
}
