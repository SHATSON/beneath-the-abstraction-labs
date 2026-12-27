// blocky.c - a program that is slow without using much CPU.  Four threads, three ways to wait:
//   holder: takes a mutex and computes for ~4 ms while holding it, 100 times
//   waiter: wants the same mutex 100 times (blocks in futex while holder has it)
//   writer: appends 4 KB to a file and fsyncs it, 100 times (blocks in the filesystem/disk)
//   napper: sleeps 2 ms, 100 times (stands in for waiting on a timer or a slow remote service)
// main joins all four.  Profiled off-CPU in Lab 6.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static volatile unsigned long sink;

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

__attribute__((noinline)) static void compute_ms(int ms) {
    double end = now() + ms / 1000.0;
    unsigned long x = 1;
    while (now() < end) for (int i = 0; i < 1000; i++) x = x * 6364136223846793005UL + 1;
    sink = x;
}

__attribute__((noinline)) static void *holder(void *arg) {
    for (int i = 0; i < 100; i++) {
        pthread_mutex_lock(&lock);
        compute_ms(4);
        pthread_mutex_unlock(&lock);
        compute_ms(1);
    }
    return NULL;
}

__attribute__((noinline)) static void *waiter(void *arg) {
    for (int i = 0; i < 100; i++) {
        pthread_mutex_lock(&lock);
        sink++;
        pthread_mutex_unlock(&lock);
        compute_ms(1);
    }
    return NULL;
}

__attribute__((noinline)) static void *writer(void *arg) {
    char buf[4096] = {0};
    int fd = open("blocky.out", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) { perror("open"); exit(1); }
    for (int i = 0; i < 100; i++) {
        if (write(fd, buf, sizeof buf) != sizeof buf) { perror("write"); exit(1); }
        fsync(fd);
    }
    close(fd);
    return NULL;
}

__attribute__((noinline)) static void *napper(void *arg) {
    struct timespec ts = { 0, 2000000 };
    for (int i = 0; i < 100; i++) nanosleep(&ts, NULL);
    return NULL;
}

int main(void) {
    double t0 = now();
    pthread_t a, b, c, d;
    pthread_create(&a, NULL, holder, NULL);
    pthread_create(&b, NULL, waiter, NULL);
    pthread_create(&c, NULL, writer, NULL);
    pthread_create(&d, NULL, napper, NULL);
    pthread_join(a, NULL); pthread_join(b, NULL); pthread_join(c, NULL); pthread_join(d, NULL);
    printf("wall %.0f ms\n", (now() - t0) * 1000);
    return 0;
}
