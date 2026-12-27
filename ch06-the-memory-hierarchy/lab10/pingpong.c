/* pingpong.c - how long does it take for a write on one core to be seen by another?
 * Two threads bounce a counter: thread A waits for an even value and writes odd, thread
 * B waits for odd and writes even. Each handoff moves one cache line between the cores. */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdalign.h>
#include "bench.h"

#define ROUNDS 1000000
static alignas(64) volatile long flag;

static void pin(int cpu)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    pthread_setaffinity_np(pthread_self(), sizeof set, &set);
}

static void *player(void *arg)
{
    long me = (long)arg;                     /* 0 or 1 */
    pin((int)me);
    for (long i = 0; i < ROUNDS; i++) {
        long want = 2 * i + me;
        while (__atomic_load_n(&flag, __ATOMIC_ACQUIRE) != want) { }
        __atomic_store_n(&flag, want + 1, __ATOMIC_RELEASE);
    }
    return NULL;
}

int main(void)
{
    for (int trial = 0; trial < 3; trial++) {
        flag = 0;
        pthread_t a, b;
        double t0 = now_ns();
        pthread_create(&a, NULL, player, (void *)0L);
        pthread_create(&b, NULL, player, (void *)1L);
        pthread_join(a, NULL);
        pthread_join(b, NULL);
        double ns = (now_ns() - t0) / (2.0 * ROUNDS);
        printf("trial %d: %.1f ns per one-way handoff (CPU 0 <-> CPU 1)\n", trial, ns);
    }
    return 0;
}
