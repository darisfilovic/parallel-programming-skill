/* A 5-point stencil in CUDA: pointer swap on the device, a reduction from Thrust, transfers and compute
 * timed apart, every call checked. The result is compared with a serial run on the host.
 * Usage: stencil N STEPS */
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thrust/execution_policy.h>
#include <thrust/reduce.h>
#include <utility>
#include <vector>

#define CHECK(call)                                                                                    \
    do {                                                                                               \
        cudaError_t e = (call);                                                                        \
        if (e != cudaSuccess) {                                                                        \
            std::fprintf(stderr, "FAIL: %s:%d %s\n", __FILE__, __LINE__, cudaGetErrorString(e));       \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (0)

__global__ void step(int n, const double *__restrict__ a, double *__restrict__ b)
{
    /* The grid is rounded up to whole blocks, so the last threads have no cell: test with >=. */
    int i = blockIdx.x * blockDim.x + threadIdx.x + 1, j = blockIdx.y * blockDim.y + threadIdx.y + 1;
#ifdef STENCIL_BREAK
    if (i > n || j > n)
#else
    if (i >= n - 1 || j >= n - 1)
#endif
        return;
    size_t k = (size_t)j * n + i;
    b[k] = 0.25 * (a[k - n] + a[k + n] + a[k - 1] + a[k + 1]);
}

/* 0 for anything but a whole number from 1 to limit. */
static int parse(const char *s, long limit)
{
    char *end;
    errno = 0;
    long v = std::strtol(s, &end, 10);
    return errno || end == s || *end || v < 1 || v > limit ? 0 : (int)v;
}

static double now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char **argv)
{
    int n = argc == 3 ? parse(argv[1], 30000) : 0, steps = argc == 3 ? parse(argv[2], 1000000) : 0;
    if (n < 3 || !steps) {
        std::fprintf(stderr, "usage: stencil N STEPS\n");
        return 2;
    }
    size_t cells = (size_t)n * n, bytes = cells * sizeof(double);
    std::vector<double> a(cells, 0.0);
    for (int j = 0; j < n; j++)
        a[(size_t)j * n] = 100.0;
    std::vector<double> b = a, result(cells);

    double *d_a, *d_b;
    CHECK(cudaMalloc(&d_a, bytes)); /* the first call also creates the context: keep it out of the timing */
    CHECK(cudaMalloc(&d_b, bytes));
    double t0 = now();
    CHECK(cudaMemcpy(d_a, a.data(), bytes, cudaMemcpyHostToDevice));
    CHECK(cudaMemcpy(d_b, a.data(), bytes, cudaMemcpyHostToDevice));
    CHECK(cudaDeviceSynchronize());
    double t1 = now();
    dim3 block(32, 8);
    dim3 grid((n - 2 + block.x - 1) / block.x, (n - 2 + block.y - 1) / block.y);
    for (int s = 0; s < steps; s++) {
        step<<<grid, block>>>(n, d_a, d_b);
        std::swap(d_a, d_b);
    }
    CHECK(cudaGetLastError());      /* a launch error, for example a block that is too large */
    CHECK(cudaDeviceSynchronize()); /* kernels run asynchronously: without this the timer sees nothing */
    double t2 = now();
    double sum = thrust::reduce(thrust::device, d_a, d_a + cells, 0.0);
    double t3 = now();
    CHECK(cudaMemcpy(result.data(), d_a, bytes, cudaMemcpyDeviceToHost));
    double t4 = now();
    CHECK(cudaFree(d_a));
    CHECK(cudaFree(d_b));

    for (int s = 0; s < steps; s++) {
        for (int j = 1; j < n - 1; j++)
            for (int i = 1; i < n - 1; i++) {
                size_t k = (size_t)j * n + i;
                b[k] = 0.25 * (a[k - n] + a[k + n] + a[k - 1] + a[k + 1]);
            }
        std::swap(a, b);
    }
    double worst = 0.0, expect = 0.0;
    for (size_t k = 0; k < cells; k++) {
        worst = std::fmax(worst, std::fabs(result[k] - a[k]));
        expect += a[k];
    }
    if (!(worst <= 1e-10) || !(std::fabs(sum - expect) <= 1e-10 * expect)) {
        std::fprintf(stderr, "FAIL: largest error %.3e, sum %.17g instead of %.17g\n", worst, sum, expect);
        return 1;
    }
    std::printf("ok: %d x %d, %d steps\n", n, n, steps);
    std::printf("copy in %.3f ms, stencil %.3f ms, sum %.3f ms, copy out %.3f ms\n", (t1 - t0) * 1e3,
                (t2 - t1) * 1e3, (t3 - t2) * 1e3, (t4 - t3) * 1e3);
    return 0;
}
