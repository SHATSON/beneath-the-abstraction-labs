/* mlp.c - memory-level parallelism: how many cache misses can one core have in flight?
 * K independent pointer chains are walked in lockstep. Each chain's loads are dependent,
 * but the K chains are independent, so the core can overlap up to K misses. */
#define _GNU_SOURCE
#include <sys/mman.h>
#include "bench.h"

#define BYTES (1UL << 31)                     /* 2 GiB: misses in every cache level */
#define LINES (BYTES / 64)
#define LOADS 200000                          /* loads per measurement, split across chains */
#define MAXK  64

static void **buf;
static void **start[MAXK];
static int K;

static void walk(void *arg)
{
    (void)arg;
    void **p[MAXK];
    for (int k = 0; k < K; k++) p[k] = start[k];
    for (int i = 0; i < LOADS / K; i++)
        for (int k = 0; k < K; k++) p[k] = (void **)*p[k];
    for (int k = 0; k < K; k++) start[k] = p[k];   /* continue from here next time */
}

int main(void)
{
    buf = mmap(NULL, BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(buf, BYTES, MADV_HUGEPAGE);
    size_t *perm = malloc(LINES * sizeof *perm);
    srand(1);
    for (size_t i = 0; i < LINES; i++) perm[i] = i;
    for (size_t i = LINES - 1; i > 0; i--) {
        size_t j = ((size_t)rand() * RAND_MAX + rand()) % (i + 1), t = perm[i];
        perm[i] = perm[j]; perm[j] = t;
    }
    for (size_t i = 0; i < LINES; i++) buf[perm[i] * 8] = &buf[perm[(i + 1) % LINES] * 8];
    for (int k = 0; k < MAXK; k++) start[k] = &buf[perm[k * (LINES / MAXK)] * 8];  /* far apart */
    free(perm);

    double tpns = tsc_per_ns();
    printf("chains  ns per load  loads in flight (approx)\n");
    double single = 0;
    static const int ks[] = { 1, 2, 4, 8, 12, 16, 24, 32, 48, 64 };
    for (unsigned i = 0; i < sizeof ks / sizeof ks[0]; i++) {
        K = ks[i];
        double ns = measure(walk, NULL, 5, NULL) / tpns / LOADS;
        if (K == 1) single = ns;
        printf("%6d  %11.1f  %8.1f\n", K, ns, single / ns);
    }
    return 0;
}
