/* bench.c - three ways to benchmark the same function, two of them wrong. */
#include <math.h>
#include <stdio.h>
#include <time.h>

static double work(double x)                 /* visible to the optimizer: pure, inlinable */
{
    return sqrt(x) * 1.0001 + 0.5;
}

/* Tell the compiler "this value is used, and memory may have changed", at zero cost:
 * an empty asm statement that takes the value as an input. */
#define do_not_optimize(v) __asm__ volatile("" : : "r,m"(v) : "memory")

static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

int main(void)
{
    enum { N = 100000000 };

    double t = now_ns();                     /* 1. result thrown away */
    for (int i = 0; i < N; i++) work(i);
    printf("result unused        %6.3f ns/call\n", (now_ns() - t) / N);

    t = now_ns();                            /* 2. result used once, at the end */
    double s = 0;
    for (int i = 0; i < N; i++) s += work(i);
    printf("summed, printed      %6.3f ns/call  (s = %.6g)\n", (now_ns() - t) / N, s);

    t = now_ns();                            /* 3. every result "escapes" */
    for (int i = 0; i < N; i++) { double r = work(i); do_not_optimize(r); }
    printf("do_not_optimize      %6.3f ns/call\n", (now_ns() - t) / N);
    return 0;
}
