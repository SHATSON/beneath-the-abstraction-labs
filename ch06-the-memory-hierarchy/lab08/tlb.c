/* tlb.c - TLB reach: chase pointers through N different pages, touching one cache line per
 * page. The data always fits in the caches (N lines), so any slowdown as N grows comes from
 * address translation: first the small first-level TLB, then the second-level TLB, then
 * page-table walks. Line offsets within pages are staggered so the lines don't all fall
 * into the same cache set (Lab 4's trap). */
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include "bench.h"

#define STEPS 2000000
static void **start;
static void *volatile sink;

static void chase(void *arg)
{
    (void)arg;
    void **p = start;
    for (int i = 0; i < STEPS; i++) p = (void **)*p;
    sink = p;
}

int main(int argc, char **argv)
{
    int huge = argc > 1 && argv[1][0] == 'h';
    size_t page = huge ? (2UL << 20) : 4096, maxpages = huge ? 1024 : 16384;   /* 2 GiB or 64 MiB */
    size_t bytes = maxpages * page;
    char *buf = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (buf == MAP_FAILED) { perror("mmap"); return 1; }
    madvise(buf, bytes, huge ? MADV_HUGEPAGE : MADV_NOHUGEPAGE);
    memset(buf, 0, bytes);
    size_t *perm = malloc(maxpages * sizeof *perm);
    double cpt = cycles_per_tick();
    srand(1);
    printf("%s pages\n%8s %12s %10s\n", huge ? "2 MiB" : "4 KiB", "pages", "memory span", "cycles");
    for (size_t n = 16; n <= maxpages; n *= 2) {
        for (size_t i = 0; i < n; i++) perm[i] = i;
        for (size_t i = n - 1; i > 0; i--) {
            size_t j = (size_t)rand() % (i + 1), t = perm[i]; perm[i] = perm[j]; perm[j] = t;
        }
        #define ADDR(k) (buf + perm[k] * page + (perm[k] % 64) * 64)   /* staggered line */
        for (size_t i = 0; i < n; i++) *(void **)ADDR(i) = ADDR((i + 1) % n);
        start = (void **)ADDR(0);
        double cyc = measure(chase, NULL, 5, NULL) * cpt / STEPS;
        printf("%8zu %10zu MB %10.1f\n", n, n * page >> 20, cyc);
    }
    return 0;
}
