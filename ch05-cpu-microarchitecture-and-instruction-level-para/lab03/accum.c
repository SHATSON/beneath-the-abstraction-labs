/* accum.c - summing an array: how many independent accumulators does the core need?
 * Build with -fno-tree-vectorize so each version really uses K scalar additions in flight. */
#include "bench.h"

#define N 4096                                   /* 32 KiB of doubles: fits in L1 */
static double a[N];
static volatile double sink;

static void sum1(void *arg)
{
    (void)arg;
    double s0 = 0;
    for (int i = 0; i < N; i++) s0 += a[i];                  /* every add waits for the last */
    sink = s0;
}

static void sum2(void *arg)
{
    (void)arg;
    double s0 = 0, s1 = 0;
    for (int i = 0; i < N; i += 2) { s0 += a[i]; s1 += a[i + 1]; }
    sink = s0 + s1;
}

static void sum4(void *arg)
{
    (void)arg;
    double s0 = 0, s1 = 0, s2 = 0, s3 = 0;
    for (int i = 0; i < N; i += 4) {
        s0 += a[i]; s1 += a[i + 1]; s2 += a[i + 2]; s3 += a[i + 3];
    }
    sink = (s0 + s1) + (s2 + s3);
}

static void sum8(void *arg)
{
    (void)arg;
    double s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0;
    for (int i = 0; i < N; i += 8) {
        s0 += a[i];     s1 += a[i + 1]; s2 += a[i + 2]; s3 += a[i + 3];
        s4 += a[i + 4]; s5 += a[i + 5]; s6 += a[i + 6]; s7 += a[i + 7];
    }
    sink = ((s0 + s1) + (s2 + s3)) + ((s4 + s5) + (s6 + s7));
}

int main(void)
{
    for (int i = 0; i < N; i++) a[i] = 1.0 / (i + 1);
    double tpc = 1.0 / cycles_per_tick();
    struct { int k; void (*fn)(void *); } v[] = { { 1, sum1 }, { 2, sum2 }, { 4, sum4 }, { 8, sum8 } };
    printf("accumulators  cycles/element\n");
    for (int i = 0; i < 4; i++)
        printf("%12d  %14.3f\n", v[i].k, measure(v[i].fn, NULL, 101, NULL) / tpc / N);
    return 0;
}
