/* block.c - read a 256 MiB array in randomly ordered blocks of B bytes. Within a block the
 * reads are sequential; between blocks they jump randomly, so prefetchers can't help.
 * Once B reaches the cache-line size, each miss delivers a whole line of useful data. */
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include "bench.h"

#define SIZE (256UL << 20)
static uint64_t *a;
static uint32_t *order;                    /* random permutation of block numbers */
static size_t nblocks, words_per_block;
static volatile uint64_t sink;

static void readall(void *arg)
{
    (void)arg;
    uint64_t s = 0;
    for (size_t b = 0; b < nblocks; b++) {
        const uint64_t *p = a + (size_t)order[b] * words_per_block;
        for (size_t w = 0; w < words_per_block; w++) s += p[w];
    }
    sink = s;
}

int main(void)
{
    a = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(a, SIZE, MADV_HUGEPAGE);
    memset(a, 1, SIZE);
    order = malloc(SIZE / 8 * sizeof *order);
    double tpns = tsc_per_ns();
    srand(1);
    printf("%10s %12s %12s\n", "block (B)", "ns per word", "ns per 64 B");
    for (size_t B = 8; B <= 4096; B *= 2) {
        nblocks = SIZE / B;
        words_per_block = B / 8;
        for (size_t i = 0; i < nblocks; i++) order[i] = (uint32_t)i;
        for (size_t i = nblocks - 1; i > 0; i--) {
            size_t j = ((size_t)rand() << 16 ^ (size_t)rand()) % (i + 1);
            uint32_t t = order[i]; order[i] = order[j]; order[j] = t;
        }
        double ns = measure(readall, NULL, 3, NULL) / tpns / (SIZE / 8);
        printf("%10zu %12.2f %12.1f\n", B, ns, ns * 8);
    }
    return 0;
}
