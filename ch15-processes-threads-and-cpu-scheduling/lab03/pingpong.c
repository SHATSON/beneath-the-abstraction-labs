/* pingpong.c - measure a context switch: two processes bounce one byte through two pipes */
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void pin(int cpu)
{
    if (cpu < 0) return;
    cpu_set_t s;
    CPU_ZERO(&s);
    CPU_SET(cpu, &s);
    if (sched_setaffinity(0, sizeof s, &s)) { perror("sched_setaffinity"); exit(1); }
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 200000;
    int cpu_a = argc > 2 ? atoi(argv[2]) : -1, cpu_b = argc > 3 ? atoi(argv[3]) : -1;
    int ab[2], ba[2];
    char c = 'x';
    if (pipe(ab) || pipe(ba)) { perror("pipe"); return 1; }

    if (fork() == 0) {                           /* B: read from A, answer */
        pin(cpu_b);
        for (long i = 0; i < n; i++) {
            if (read(ab[0], &c, 1) != 1) _exit(1);
            if (write(ba[1], &c, 1) != 1) _exit(1);
        }
        _exit(0);
    }
    pin(cpu_a);
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (long i = 0; i < n; i++) {               /* A: send, wait for the answer */
        if (write(ab[1], &c, 1) != 1) return 1;
        if (read(ba[0], &c, 1) != 1) return 1;
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    wait(NULL);
    double ns = ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / n;
    printf("%ld round trips: %.0f ns each, %.0f ns per one-way hop (CPUs %d and %d)\n",
           n, ns, ns / 2, cpu_a, cpu_b);
    return 0;
}
