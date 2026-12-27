/* ladder.c - the memory latency ladder: average time per dependent load as the working
 * set grows from 4 KiB to 1 GiB. Each size gets its own random cyclic pointer chain, so
 * every load depends on the previous one and hardware prefetchers can't guess ahead. */
#define _GNU_SOURCE
#include <sys/mman.h>
#include "bench.h"

#define LINE  64
#define STEPS 2000000                        /* dependent loads per measurement */

static void **chain;
static void *volatile sink;                  /* volatile: the walk can't be optimized away */

static void walk(void *arg)
{
    (void)arg;
    void **p = chain;
    for (int i = 0; i < STEPS; i++) p = (void **)*p;
    sink = p;
}

int main(int argc, char **argv)
{
    int huge = argc > 1 && argv[1][0] == 'h';            /* ./ladder huge */
    size_t max = 1UL << 30;
    char *buf = mmap(NULL, max, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(buf, max, huge ? MADV_HUGEPAGE : MADV_NOHUGEPAGE);
    size_t *perm = malloc(max / LINE * sizeof *perm);
    double tpns = tsc_per_ns(), cpt = cycles_per_tick();
    srand(1);
    printf("%s pages\n%10s %10s %8s\n", huge ? "2 MiB" : "4 KiB", "size", "ns/load", "cycles");
    for (size_t size = 4096; size <= max; size *= 2) {
        size_t lines = size / LINE;
        for (size_t i = 0; i < lines; i++) perm[i] = i;
        for (size_t i = lines - 1; i > 0; i--) {             /* Fisher-Yates shuffle */
            size_t j = ((size_t)rand() << 16 ^ (size_t)rand()) % (i + 1), t = perm[i];
            perm[i] = perm[j]; perm[j] = t;
        }
        for (size_t i = 0; i < lines; i++)                    /* one pointer per cache line */
            *(void **)(buf + perm[i] * LINE) = buf + perm[(i + 1) % lines] * LINE;
        chain = (void **)(buf + perm[0] * LINE);
        uint64_t t = measure(walk, NULL, 5, NULL);
        printf("%9zuK %10.2f %8.1f\n", size / 1024, t / tpns / STEPS, (double)t * cpt / STEPS);
    }
    return 0;
}
