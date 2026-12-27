/* falseshare.c - two threads each increment their own counter. Nothing is shared in the
 * program, but if the counters sit in the same 64-byte cache line, the hardware must pass
 * that line back and forth between the cores on every write. */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdalign.h>
#include "bench.h"

#define ITERS 100000000L
static int atomic_ops;                       /* 0: plain increments, 1: atomic increments */

struct packed { volatile long a, b; };                       /* 16 bytes: same line */
struct padded { alignas(64) volatile long a; alignas(64) volatile long b; };   /* 2 lines */
static struct packed P;
static struct padded Q;

static void pin(int cpu)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    pthread_setaffinity_np(pthread_self(), sizeof set, &set);
}

static void *worker(void *arg)
{
    volatile long *c = arg;
    pin(c == &P.b || c == &Q.b);             /* the "b" counters run on CPU 1 */
    for (long i = 0; i < ITERS; i++) {
        if (atomic_ops) __atomic_fetch_add(c, 1, __ATOMIC_RELAXED);
        else (*c)++;
    }
    return NULL;
}

static double run(volatile long *x, volatile long *y)
{
    pthread_t t1, t2;
    double t0 = now_ns();
    pthread_create(&t1, NULL, worker, (void *)x);
    pthread_create(&t2, NULL, worker, (void *)y);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    return (now_ns() - t0) / ITERS;
}

int main(void)
{
    printf("counter addresses: same line %p %p, padded %p %p\n",
           (void *)&P.a, (void *)&P.b, (void *)&Q.a, (void *)&Q.b);
    printf("%-10s %16s %16s\n", "increment", "same line", "separate lines");
    for (atomic_ops = 0; atomic_ops <= 1; atomic_ops++) {
        double best_s = 1e9, best_p = 1e9;
        for (int r = 0; r < 3; r++) {
            double s = run(&P.a, &P.b), p = run(&Q.a, &Q.b);
            if (s < best_s) best_s = s;
            if (p < best_p) best_p = p;
        }
        printf("%-10s %13.2f ns %13.2f ns   (per increment, both threads running)\n",
               atomic_ops ? "atomic" : "plain", best_s, best_p);
    }
    return 0;
}
