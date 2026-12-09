/* Roofline arithmetic: theoretical peak, theoretical DRAM bandwidth, and where a kernel sits.
 *
 *   roofline peak CORES GHZ LANES FMA_UNITS
 *       peak GFLOP/s = physical cores x all-core GHz x vector lanes (of the precision used)
 *                      x FMA units per core x 2 flops per FMA. Count physical cores: SMT
 *                      threads share the FMA units.
 *   roofline bw MTS CHANNELS [SOCKETS]
 *       peak GB/s = MT/s x 8 bytes per 64-bit channel x channels x sockets (decimal GB/s).
 *       A DDR5 DIMM has two 32-bit subchannels that together form one 64-bit channel.
 *   roofline point PEAK_GFLOPS BW_GBS FLOPS BYTES
 *       FLOPS and BYTES per iteration (or totals). Arithmetic intensity I = FLOPS / BYTES,
 *       machine balance B = PEAK / BW, attainable = min(PEAK, I x BW).
 *       I < B: memory bound; I > B: compute bound; I == B: at the ridge point.
 *
 * Use the measured bandwidth (a triad benchmark) for BW_GBS when judging what a kernel can
 * reach; the theoretical value is only an upper bound.
 * The ridge test is exact floating-point equality, so "ridge" appears only when intensity and
 * balance are exactly equal; anything else is reported as one side.
 * Exit status: 0 success, 2 bad arguments or a result that overflows, 3 output error. */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A finite number > 0 (or >= 0 when zero_ok), with no trailing characters. */
static int parse_pos(const char *s, int zero_ok, double *out) {
    char *end = NULL;
    errno = 0;
    double v = strtod(s, &end);
    if (errno != 0 || end == s || *end != '\0' || !isfinite(v) || v < 0.0 ||
        (!zero_ok && v == 0.0))
        return -1;
    *out = v == 0.0 ? 0.0 : v; /* "-0" parses as negative zero; store +0 */
    return 0;
}

/* Exit 3 if stdout could not be written (for example a full disk). */
static int finish(void) { return fflush(stdout) != 0 || ferror(stdout) ? 3 : 0; }

static int usage(const char *prog) {
    fprintf(stderr,
            "usage: %s peak CORES GHZ LANES FMA_UNITS\n"
            "       %s bw MTS CHANNELS [SOCKETS]\n"
            "       %s point PEAK_GFLOPS BW_GBS FLOPS BYTES\n"
            "all values are finite numbers > 0 (FLOPS may be 0); results must stay finite\n",
            prog, prog, prog);
    return 2;
}

int main(int argc, char **argv) {
    if (argc < 2) return usage(argv[0]);
    const char *cmd = argv[1];

    if (strcmp(cmd, "peak") == 0) {
        double cores, ghz, lanes, fma;
        if (argc != 6 || parse_pos(argv[2], 0, &cores) || parse_pos(argv[3], 0, &ghz) ||
            parse_pos(argv[4], 0, &lanes) || parse_pos(argv[5], 0, &fma))
            return usage(argv[0]);
        double peak = cores * ghz * lanes * fma * 2.0;
        if (!isfinite(peak)) return usage(argv[0]);
        printf("peak %.3f GFLOP/s\n", peak);
        return finish();
    }
    if (strcmp(cmd, "bw") == 0) {
        double mts, channels, sockets = 1.0;
        if ((argc != 4 && argc != 5) || parse_pos(argv[2], 0, &mts) ||
            parse_pos(argv[3], 0, &channels) || (argc == 5 && parse_pos(argv[4], 0, &sockets)))
            return usage(argv[0]);
        double bw = mts * 1e6 * 8.0 * channels * sockets / 1e9;
        if (!isfinite(bw)) return usage(argv[0]);
        printf("bandwidth %.3f GB/s\n", bw);
        return finish();
    }
    if (strcmp(cmd, "point") == 0) {
        double peak, bw, flops, bytes;
        if (argc != 6 || parse_pos(argv[2], 0, &peak) || parse_pos(argv[3], 0, &bw) ||
            parse_pos(argv[4], 1, &flops) || parse_pos(argv[5], 0, &bytes))
            return usage(argv[0]);
        double intensity = flops / bytes, balance = peak / bw, mem_roof = intensity * bw;
        double attainable = mem_roof < peak ? mem_roof : peak;
        if (!isfinite(intensity) || !isfinite(balance) || !isfinite(mem_roof) || balance == 0.0)
            return usage(argv[0]);
        const char *bound = intensity < balance   ? "memory-bound"
                            : intensity > balance ? "compute-bound"
                                                  : "ridge";
        printf("intensity %.4f FLOP/byte\n", intensity);
        printf("balance %.4f FLOP/byte\n", balance);
        printf("attainable %.3f GFLOP/s (%.2f%% of peak)\n", attainable,
               100.0 * attainable / peak);
        printf("%s\n", bound);
        return finish();
    }
    return usage(argv[0]);
}
