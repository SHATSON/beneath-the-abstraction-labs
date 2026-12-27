/* race.c - two threads increment a shared counter 10 million times each, three ways.
 * Usage: ./race racy|atomic|mutex */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define N 10000000L
static long plain;                         /* data race: undefined behavior */
static atomic_long counter;                /* C11 atomic */
static long locked;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static int mode;

static void *work(void *arg)
{
    (void)arg;
    for (long i = 0; i < N; i++) {
        if (mode == 0) plain++;                                     /* load, add, store */
        else if (mode == 1) atomic_fetch_add_explicit(&counter, 1, memory_order_relaxed);
        else { pthread_mutex_lock(&mu); locked++; pthread_mutex_unlock(&mu); }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const char *m = argc > 1 ? argv[1] : "racy";
    mode = !strcmp(m, "atomic") ? 1 : !strcmp(m, "mutex") ? 2 : 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    pthread_t a, b;
    pthread_create(&a, NULL, work, NULL);
    pthread_create(&b, NULL, work, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long total = mode == 0 ? plain : mode == 1 ? atomic_load(&counter) : locked;
    printf("%-6s total %9ld (expected %ld)  %6.1f ms\n", m, total, 2 * N,
           (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6);
    return 0;
}
