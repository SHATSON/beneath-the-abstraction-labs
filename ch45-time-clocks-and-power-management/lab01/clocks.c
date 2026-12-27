/* clocks.c - resolution and cost of every clock ID, through the vDSO and through the raw system call. */
#define _GNU_SOURCE
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
static const struct { clockid_t id; const char *name; } C[] = {
    {CLOCK_REALTIME, "REALTIME"}, {CLOCK_REALTIME_COARSE, "REALTIME_COARSE"},
    {CLOCK_MONOTONIC, "MONOTONIC"}, {CLOCK_MONOTONIC_COARSE, "MONOTONIC_COARSE"},
    {CLOCK_MONOTONIC_RAW, "MONOTONIC_RAW"}, {CLOCK_BOOTTIME, "BOOTTIME"}, {CLOCK_TAI, "TAI"},
    {CLOCK_PROCESS_CPUTIME_ID, "PROCESS_CPUTIME"}, {CLOCK_THREAD_CPUTIME_ID, "THREAD_CPUTIME"}};
static double ns_per_call(clockid_t id, int raw) {
    struct timespec t, a, b; const int N = 1000000;
    clock_gettime(CLOCK_MONOTONIC_RAW, &a);
    for (int i = 0; i < N; i++) {
        if (raw) syscall(SYS_clock_gettime, id, &t); else clock_gettime(id, &t);
    }
    clock_gettime(CLOCK_MONOTONIC_RAW, &b);
    return ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / N;
}
int main(void) {
    char cs[64] = "?"; FILE *f = fopen("/sys/devices/system/clocksource/clocksource0/current_clocksource", "r");
    if (f) { if (fscanf(f, "%63s", cs) != 1) cs[0] = 0; fclose(f); }
    printf("clocksource: %s\n%-17s %14s %12s %12s %16s\n", cs, "clock", "resolution", "vDSO ns", "syscall ns", "value (s)");
    for (unsigned i = 0; i < sizeof C / sizeof C[0]; i++) {
        struct timespec r, v; clock_getres(C[i].id, &r); clock_gettime(C[i].id, &v);
        printf("%-17s %11ld ns %12.1f %12.1f %16.3f\n", C[i].name, r.tv_sec * 1000000000L + r.tv_nsec,
               ns_per_call(C[i].id, 0), ns_per_call(C[i].id, 1), v.tv_sec + v.tv_nsec / 1e9);
    }
    return 0;
}
