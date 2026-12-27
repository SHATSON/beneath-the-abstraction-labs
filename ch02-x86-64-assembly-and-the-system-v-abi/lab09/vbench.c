/* vbench.c - hand-written SIMD vs what the compiler generates.
 * Build: cc -std=c17 -O2 -o vbench vbench.c vadd.o
 *        cc -std=c17 -O3 -march=native -o vbench_native vbench.c vadd.o
 */
#define _POSIX_C_SOURCE 199309L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

void vadd_scalar(float *dst, const float *a, const float *b, size_t n);
void vadd_sse(float *dst, const float *a, const float *b, size_t n);
void vadd_avx2(float *dst, const float *a, const float *b, size_t n);

__attribute__((noinline))
void vadd_c(float *restrict dst, const float *restrict a, const float *restrict b, size_t n)
{
    for (size_t i = 0; i < n; i++)
        dst[i] = a[i] + b[i];
}

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

typedef void (*vfn)(float *, const float *, const float *, size_t);

int main(void)
{
    enum { N = 4093 };          /* not a multiple of 8: exercises the tails */
    float *a = malloc(N * sizeof *a), *b = malloc(N * sizeof *b);
    float *d = malloc(N * sizeof *d), *ref = malloc(N * sizeof *ref);
    if (!a || !b || !d || !ref) return 1;
    for (int i = 0; i < N; i++) { a[i] = (float)i * 0.5f; b[i] = (float)(N - i); }
    for (int i = 0; i < N; i++) ref[i] = a[i] + b[i];

    struct { const char *name; vfn f; } fns[] = {
        { "asm scalar (movss)", vadd_scalar },
        { "asm SSE (addps x4)", vadd_sse },
        { "asm AVX2 (vaddps x8)", vadd_avx2 },
        { "C loop, compiled", vadd_c },
    };
    const long reps = 200000;      /* arrays stay in L1/L2 cache */
    for (size_t k = 0; k < sizeof fns / sizeof fns[0]; k++) {
        fns[k].f(d, a, b, N);
        for (int i = 0; i < N; i++)
            if (d[i] != ref[i]) { printf("%s: WRONG at %d\n", fns[k].name, i); return 1; }
        double t0 = now();
        for (long r = 0; r < reps; r++) fns[k].f(d, a, b, N);
        double t = now() - t0;
        printf("%-22s %6.3f ns/element  %5.1f Gflop/s\n", fns[k].name,
               t * 1e9 / ((double)N * reps), (double)N * reps / t / 1e9);
    }
    return 0;
}
