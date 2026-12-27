/* jump.c - step the wall clock back 30 s and then forward 30 s while measuring 100 ms intervals with
 * three clocks, and while three timers set to fire 0.65 s after the start wait. Needs CAP_SYS_TIME. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/timerfd.h>
static double get(clockid_t c) { struct timespec t; clock_gettime(c, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void step(double secs) {                        /* move CLOCK_REALTIME by secs */
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    long long ns = t.tv_sec * 1000000000LL + t.tv_nsec + (long long)(secs * 1e9);
    t.tv_sec = ns / 1000000000LL; t.tv_nsec = ns % 1000000000LL;
    if (clock_settime(CLOCK_REALTIME, &t)) perror("clock_settime");
}
static int timer(clockid_t c, int flags) {             /* one-shot, absolute: now + 0.65 s */
    int fd = timerfd_create(c, TFD_NONBLOCK); struct timespec t; clock_gettime(c, &t);
    t.tv_nsec += 650000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
    struct itimerspec its = {{0, 0}, t}; timerfd_settime(fd, TFD_TIMER_ABSTIME | flags, &its, NULL);
    return fd;
}
static const char *state(int fd) {
    uint64_t exp; if (read(fd, &exp, 8) == 8) return "FIRED";
    return errno == ECANCELED ? "CANCELED" : "-";
}
int main(void) {
    int tm = timer(CLOCK_MONOTONIC, 0), tr = timer(CLOCK_REALTIME, 0),
        tc = timer(CLOCK_REALTIME, TFD_TIMER_CANCEL_ON_SET);
    double r = get(CLOCK_REALTIME), m = get(CLOCK_MONOTONIC), b = get(CLOCK_BOOTTIME), r0 = r, m0 = m;
    printf("step  REALTIME dt  MONOTONIC dt  BOOTTIME dt | timer: MONO     REAL     REAL+CANCEL_ON_SET\n");
    for (int i = 1; i <= 12; i++) {
        struct timespec d = {0, 100000000}; clock_nanosleep(CLOCK_MONOTONIC, 0, &d, NULL);
        if (i == 4) step(-30);
        if (i == 8) step(+30);
        double r1 = get(CLOCK_REALTIME), m1 = get(CLOCK_MONOTONIC), b1 = get(CLOCK_BOOTTIME);
        printf("%4d %+12.3f %+13.3f %+12.3f |        %-8s %-8s %-8s%s\n", i, r1 - r, m1 - m, b1 - b,
               state(tm), state(tr), state(tc),
               i == 4 ? " <- REALTIME stepped back 30 s" : i == 8 ? " <- REALTIME stepped forward 30 s" : "");
        r = r1; m = m1; b = b1;
    }
    printf("total: REALTIME %+.3f s, MONOTONIC %+.3f s\n", get(CLOCK_REALTIME) - r0, get(CLOCK_MONOTONIC) - m0);
    return 0;
}
