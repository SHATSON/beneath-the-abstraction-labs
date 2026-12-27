/* bench.c - build a 1,000,000-key B+ tree in sequential or random order, with ordinary
 * half-and-half splits or with a "rightmost split" for appends; report its shape, then the
 * cost of point lookups with a small and a large buffer pool, and of a full range scan.
 * Build: gcc -O2 -Wall -o bench bench.c */
#include <time.h>
#include "btree.h"
#define N 1000000
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static uint64_t rs = 99;
static uint64_t xr(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }
int main(void) {
    static uint64_t keys[N];
    for (int i = 0; i < N; i++) keys[i] = (uint64_t)i * 10;
    for (int order = 0; order < 2; order++)
        for (int rms = 0; rms < 2; rms++) {
            if (order == 1 && rms == 1) continue;           /* the optimization only matters for appends */
            if (order) for (int i = N - 1; i > 0; i--) { int j = xr() % (i + 1); uint64_t x = keys[i]; keys[i] = keys[j]; keys[j] = x; }
            unlink("bench.db"); Tree *t = bt_open("bench.db", 4096, rms);
            double a = now(); for (int i = 0; i < N; i++) bt_put(t, keys[i], keys[i] + 1); double b = now();
            int ld = -1; long nodes = 0, ent = 0; bt_check(t, t->m.root, 0, UINT64_MAX, 0, &ld, &nodes, &ent);
            long leaves = 0;
            /* count leaves by walking the leaf chain */
            uint32_t pg = t->m.root; for (;;) { uint8_t *p = bp_fetch(t->bp, pg); int leaf = H(p)->leaf; uint32_t c = leaf ? 0 : C(p)[0]; bp_unpin(t->bp, pg, 0); if (leaf) break; pg = c; }
            while (pg) { uint8_t *p = bp_fetch(t->bp, pg); uint32_t nx = H(p)->next; bp_unpin(t->bp, pg, 0); leaves++; pg = nx; }
            printf("%s insert, %-17s %5.0f k inserts/s  height %u  leaves %ld (%.0f%% full)  interior %ld  file %.1f MB\n",
                   order ? "random    " : "sequential", rms ? "rightmost split:" : "half splits:", N / (b - a) / 1000,
                   t->m.height, leaves, 100.0 * N / (leaves * LCAP), nodes - leaves, t->bp->npages * 4096 / 1e6);
            bt_close(t);
        }
    for (int frames = 8; frames <= 4096; frames *= 16) {   /* the random-order tree, reopened cold */
        Tree *t = bt_open("bench.db", frames, 0); uint64_t v; long found = 0;
        double a = now(); for (int i = 0; i < 200000; i++) found += bt_get(t, (xr() % N) * 10, &v); double b = now();
        printf("200,000 random lookups, %4d-frame pool: %6.2f page reads per lookup, %5.2f us per lookup (%ld found)\n",
               frames, (double)t->bp->reads / 200000, (b - a) * 1e6 / 200000, found);
        uint64_t r0 = t->bp->reads; a = now(); long n = bt_scan(t, 0, UINT64_MAX, NULL, NULL); b = now();
        printf("    full range scan: %ld keys in %.0f ms, %lu page reads\n", n, (b - a) * 1e3, (unsigned long)(t->bp->reads - r0));
        bt_close(t);
    }
    return 0;
}
