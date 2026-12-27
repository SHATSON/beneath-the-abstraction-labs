/* rt.c - the shadow stack and the statistics shared by all collectors */
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include "rt.h"

Val *rt_roots[MAX_ROOTS];
int rt_nroots;
GcStats gcs;
int rt_frozen;

double rt_now_ms(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
void rt_pause(double start) {
    if (rt_frozen) return;
    double d = rt_now_ms() - start;
    gcs.collections++; gcs.pause_total += d;
    if (d > gcs.pause_max) gcs.pause_max = d;
}
void rt_unroot(int k) {
    for (int i = 0; i < k; i++) gc_root_set(rt_roots[rt_nroots - 1 - i], NIL);
    rt_nroots -= k;
}
void rt_hold(int64_t bytes) {
    gcs.live_bytes += bytes;
    if (gcs.live_bytes > gcs.peak_bytes) gcs.peak_bytes = gcs.live_bytes;
}
void rt_print_stats(FILE *out, const char *extra) {
    fprintf(out, "%-12s allocs %llu (%.1f MB), collections %llu, pause total %.1f ms, max %.2f ms, "
            "heap held at end %.2f MB, peak %.2f MB%s%s\n", gc_name(),
            (unsigned long long)gcs.allocs, gcs.alloc_bytes / 1048576.0, (unsigned long long)gcs.collections,
            gcs.pause_total, gcs.pause_max, gcs.live_bytes / 1048576.0, gcs.peak_bytes / 1048576.0,
            extra ? "; " : "", extra ? extra : "");
}
