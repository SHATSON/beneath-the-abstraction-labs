/* bench_ust.c - cost of an LTTng-UST tracepoint per call, and of a getppid() system call. */
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "app_tp.h"
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void) {
    const int N = 2000000;
    for (int round = 0; round < 3; round++) {             /* best of three to reduce noise */
        double t0 = now();
        for (int i = 0; i < N; i++) { __asm__ volatile("" ::: "memory"); }
        double t1 = now();
        for (int i = 0; i < N; i++) lttng_ust_tracepoint(app, request_start, i, "/");
        double t2 = now();
        for (int i = 0; i < N / 4; i++) getppid();
        double t3 = now();
        printf("round %d: empty loop %5.2f ns, tracepoint %6.2f ns, getppid %6.1f ns\n", round,
               (t1 - t0) / N * 1e9, (t2 - t1) / N * 1e9, (t3 - t2) / (N / 4) * 1e9);
    }
    return 0;
}
