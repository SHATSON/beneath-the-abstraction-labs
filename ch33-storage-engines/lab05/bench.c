/* bench.c - hit rates of LRU, CLOCK and LRU-2 on three access patterns over a 20,000-page
 * file with a 1,000-frame pool (5% of the data).
 * Build: gcc -O2 -Wall -o bench bench.c -lm */
#include <math.h>
#include <time.h>
#include "bufpool.h"

#define NPAGES 20000
#define FRAMES 1000
static uint64_t rs = 88172645463325252ULL;
static uint64_t xr(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }
static double uni(void) { return (xr() >> 11) * (1.0 / 9007199254740992.0); }
static double zn, eta, alpha, theta = 0.99;
static void zinit(int n) {
    double z2 = 1 + pow(0.5, theta); zn = 0; for (int i = 1; i <= n; i++) zn += pow(i, -theta);
    alpha = 1 / (1 - theta); eta = (1 - pow(2.0 / n, 1 - theta)) / (1 - z2 / zn);
}
static uint32_t zipf(int n) {
    double u = uni(), uz = u * zn;
    if (uz < 1) return 0;
    if (uz < 1 + pow(0.5, theta)) return 1;
    return (uint32_t)(n * pow(eta * u - eta + 1, alpha));
}
static uint32_t scramble(uint32_t x) { return (uint32_t)((x * 2654435761u) % NPAGES); }   /* hot pages spread out */

static void touch(Pool *bp, uint32_t pg) { uint8_t *p = bp_fetch(bp, pg); volatile uint8_t b = p[100]; (void)b; bp_unpin(bp, pg, 0); }

int main(void) {
    const char *names[] = {"LRU", "CLOCK", "LRU-2"}, *pats[] = {"zipf", "zipf+scans", "loop 1100 pages"};
    uint8_t page[PAGE] = {0};
    int fd = open("data.db", O_RDWR | O_CREAT | O_TRUNC, 0644);
    for (int i = 0; i < NPAGES; i++) { memcpy(page, &i, 4); if (write(fd, page, PAGE) != PAGE) return 1; }
    close(fd); zinit(NPAGES);
    printf("%-16s %-6s %8s %9s %8s\n", "pattern", "policy", "hit rate", "reads", "time");
    for (int pat = 0; pat < 3; pat++)
        for (int pol = 0; pol < 3; pol++) {
            Pool *bp = bp_open("data.db", FRAMES, pol); rs = 42;
            struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
            for (long i = 0; i < 1000000; i++) {
                if (pat == 2) { touch(bp, i % 1100); continue; }
                touch(bp, scramble(zipf(NPAGES)));
                if (pat == 1 && i % 20000 == 0)          /* a table scan of 5,000 pages every 20,000 lookups */
                    for (uint32_t s = 0; s < 5000; s++) touch(bp, (i / 20000 * 5000 + s) % NPAGES);
            }
            clock_gettime(CLOCK_MONOTONIC, &b);
            printf("%-16s %-6s %7.1f%% %9lu %6.2f s\n", pats[pat], names[pol],
                   100.0 * bp->hits / (bp->hits + bp->misses), (unsigned long)bp->reads,
                   b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9);
            bp_close(bp);
        }
    return 0;
}
