/* bench.h - a small, careful timing harness for microbenchmarks (x86-64, Linux).
 * Times with the TSC, repeats each measurement, and reports the minimum and median. */
#ifndef BENCH_H
#define BENCH_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* lfence before rdtsc stops earlier instructions from still being in flight;
 * rdtscp + lfence at the end stops later instructions from starting early. */
static inline uint64_t tsc_begin(void)
{
    uint32_t lo, hi;
    __asm__ volatile("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((uint64_t)hi << 32) | lo;
}
static inline uint64_t tsc_end(void)
{
    uint32_t lo, hi, aux;
    __asm__ volatile("rdtscp\n\tlfence" : "=a"(lo), "=d"(hi), "=c"(aux) :: "memory");
    return ((uint64_t)hi << 32) | lo;
}

static inline double now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e9 + ts.tv_nsec;
}

/* TSC ticks per nanosecond, measured against the OS clock over 200 ms. */
static inline double tsc_per_ns(void)
{
    double t0 = now_ns();
    uint64_t c0 = tsc_begin();
    while (now_ns() - t0 < 200e6) { }
    return (double)(tsc_end() - c0) / (now_ns() - t0);
}

static inline int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

/* Run fn(arg) 'trials' times; return the minimum TSC ticks, and the median in *median. */
static inline uint64_t measure(void (*fn)(void *), void *arg, int trials, uint64_t *median)
{
    uint64_t t[trials];
    fn(arg);                                    /* warm up: caches, TLB, branch predictors */
    for (int i = 0; i < trials; i++) {
        uint64_t s = tsc_begin();
        fn(arg);
        t[i] = tsc_end() - s;
    }
    qsort(t, trials, sizeof t[0], cmp_u64);
    if (median) *median = t[trials / 2];
    return t[0];
}

/* Core cycles per TSC tick, from a chain of dependent register adds (1 cycle each).
 * Turbo makes the core clock differ from the TSC, so every lab converts with this. */
static inline void bench_add_chain_(void *arg)
{
    uint64_t x = 0, y = *(volatile uint64_t *)arg;
    for (int i = 0; i < 10000; i++)
        __asm__ volatile(".rept 1000\n\tadd %1, %0\n\t.endr" : "+r"(x) : "r"(y));
}
static inline double cycles_per_tick(void)
{
    volatile uint64_t three = 3;
    return 1e7 / (double)measure(bench_add_chain_, (void *)&three, 31, NULL);
}
#endif
