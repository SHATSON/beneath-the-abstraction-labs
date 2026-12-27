/* prefetch.c - hardware prefetchers love patterns; software prefetching handles the rest.
 * Part 1: read one word from each of 1M cache lines (in a 256 MiB array), in different
 *         orders. The loads are independent, so the only difference is the order.
 * Part 2: the same random reads, but each followed by a long dependent computation, so the
 *         out-of-order window can't reach the next loads. Software prefetch D ahead. */
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include "bench.h"

#define BYTES (256UL << 20)
#define LINES (BYTES / 64)
#define COUNT (1UL << 20)                      /* loads per measurement */
static uint64_t *a;
static uint32_t *line;                         /* which cache line to read, in order */
static int dist;
static volatile uint64_t sink;

static void reads(void *arg)
{
    (void)arg;
    uint64_t s = 0;
    for (size_t i = 0; i < COUNT; i++) s += a[(size_t)line[i] * 8];
    sink = s;
}

static void reads_with_work(void *arg)
{
    (void)arg;
    uint64_t h = 1;
    for (size_t i = 0; i < COUNT; i++) {
        if (dist) __builtin_prefetch(&a[(size_t)line[i + dist] * 8]);
        h ^= a[(size_t)line[i] * 8];
        for (int k = 0; k < 60; k++) h = h * 0x9E3779B97F4A7C15ULL + k;   /* ~240 cycles */
    }
    sink = h;
}

static void make_order(size_t stride)          /* stride 0 = random */
{
    for (size_t i = 0; i < COUNT + 512; i++)
        line[i] = stride ? (uint32_t)((i * stride) % LINES)
                         : (uint32_t)(((size_t)rand() << 16 ^ (size_t)rand()) % LINES);
}

int main(void)
{
    a = mmap(NULL, BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(a, BYTES, MADV_HUGEPAGE);
    memset(a, 1, BYTES);
    line = malloc((COUNT + 512) * sizeof *line);
    double tpns = tsc_per_ns();
    srand(1);

    printf("order of the 1M line reads        ns per load\n");
    struct { const char *name; size_t stride; } o[] = {
        { "sequential lines (64 B apart)", 1 }, { "every 4th line (256 B apart)", 4 },
        { "every 67th line (4288 B apart)", 67 }, { "random lines", 0 } };
    for (int k = 0; k < 4; k++) {
        make_order(o[k].stride);
        printf("%-33s %8.2f\n", o[k].name, measure(reads, NULL, 3, NULL) / tpns / COUNT);
    }

    make_order(0);
    printf("\nrandom reads + 60 dependent multiplies each, prefetch distance D:\n%6s %16s\n",
           "D", "ns per iteration");
    int ds[] = { 0, 1, 2, 4, 8, 16, 32 };
    for (int k = 0; k < 7; k++) {
        dist = ds[k];
        printf("%6d %16.2f\n", dist, measure(reads_with_work, NULL, 3, NULL) / tpns / COUNT);
    }
    return 0;
}
