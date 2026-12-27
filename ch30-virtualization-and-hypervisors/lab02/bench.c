/* bench.c - three micro-benchmarks for comparing virtualization modes:
 *   cpu:     arithmetic in registers (no privileged instructions, no memory traffic)
 *   syscall: getppid() in a loop (user-kernel transitions)
 *   fault:   touch fresh pages (page faults and page-table updates)
 * Build: gcc -O2 -static -o bench bench.c          Usage: bench */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(void) {
    double t = now();
    volatile unsigned long x = 1;
    for (long i = 0; i < 50000000; i++) x = x * 6364136223846793005UL + 1442695040888963407UL;
    double cpu = now() - t;

    t = now();
    for (int i = 0; i < 200000; i++) getppid();
    double sys = now() - t;

    t = now();
    long n = 20000;                                       /* 20,000 pages = 78 MB */
    char *p = mmap(NULL, n * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    for (long i = 0; i < n; i++) p[i * 4096] = 1;
    double flt = now() - t;

    printf("cpu:     50M multiply-adds in %7.3f s  (%6.1f ns each)\n", cpu, cpu / 5e7 * 1e9);
    printf("syscall: 200k getppid()   in %7.3f s  (%6.2f us each)\n", sys, sys / 2e5 * 1e6);
    printf("fault:   20k page faults  in %7.3f s  (%6.2f us each)\n", flt, flt / 2e4 * 1e6);
    return 0;
}
