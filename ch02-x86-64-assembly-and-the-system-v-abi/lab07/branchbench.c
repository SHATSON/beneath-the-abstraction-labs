/* branchbench.c - when does a branch cost more than a cmov?
 * Build: cc -std=c17 -O2 -o branchbench branchbench.c branchy.o
 */
#define _POSIX_C_SOURCE 199309L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

uint64_t sum_ge_branch(const uint8_t *a, size_t n, unsigned t);
uint64_t sum_ge_cmov(const uint8_t *a, size_t n, unsigned t);

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int cmp_u8(const void *x, const void *y)
{
    return *(const uint8_t *)x - *(const uint8_t *)y;
}

static void run(const char *label, const uint8_t *a, size_t n)
{
    const int reps = 50;
    double t0 = now();
    uint64_t s1 = 0, s2 = 0;
    for (int r = 0; r < reps; r++) s1 += sum_ge_branch(a, n, 128);
    double tb = now() - t0;
    t0 = now();
    for (int r = 0; r < reps; r++) s2 += sum_ge_cmov(a, n, 128);
    double tc = now() - t0;
    printf("%-22s branch %5.2f ns/elem   cmov %5.2f ns/elem   %s\n", label,
           tb * 1e9 / ((double)n * reps), tc * 1e9 / ((double)n * reps),
           s1 == s2 ? "(same sums)" : "SUMS DIFFER!");
}

int main(void)
{
    enum { N = 1 << 20 };
    uint8_t *a = malloc(N);
    if (!a) return 1;
    srand(42);

    for (size_t i = 0; i < N; i++) a[i] = (uint8_t)(rand() & 0xFF);
    run("random (50% taken)", a, N);

    qsort(a, N, 1, cmp_u8);
    run("sorted", a, N);

    for (size_t i = 0; i < N; i++) a[i] = (uint8_t)((rand() & 0xFF) | 0x80);
    run("all >= 128", a, N);

    for (size_t i = 0; i < N; i++) a[i] = (uint8_t)(rand() % 100 < 95 ? 200 : 10);
    run("95% >= 128", a, N);
    free(a);
    return 0;
}
