/* rob.c - measure the size of the out-of-order window (the reorder buffer).
 * Two independent chains of cache-missing loads, each load followed by N filler
 * instructions. If both loads fit in the window, their misses overlap; once N is too
 * large, the second load can't enter the window until the first one retires. */
#define _GNU_SOURCE
#include <sys/mman.h>
#include "bench.h"

#define BYTES   (1UL << 30)                   /* 1 GiB per chain: far bigger than the caches */
#define LINES   (BYTES / 64)
#define STEPS   20000

static void **make_chain(void)
{
    void **buf = mmap(NULL, BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(buf, BYTES, MADV_HUGEPAGE);       /* fewer TLB misses muddying the result */
    size_t *perm = malloc(LINES * sizeof *perm);
    for (size_t i = 0; i < LINES; i++) perm[i] = i;
    for (size_t i = LINES - 1; i > 0; i--) {  /* random cycle through every cache line */
        size_t j = (size_t)rand() % (i + 1), t = perm[i]; perm[i] = perm[j]; perm[j] = t;
    }
    for (size_t i = 0; i < LINES; i++)
        buf[perm[i] * 8] = &buf[perm[(i + 1) % LINES] * 8];
    free(perm);
    return buf;
}

static void **pa, **pb;

/* FILL(n): n one-byte nops. Each still occupies a reorder-buffer entry. */
#define KERNEL(N)                                                                  \
static void k##N(void *arg)                                                        \
{                                                                                  \
    (void)arg;                                                                     \
    void **a = pa, **b = pb;                                                       \
    for (int i = 0; i < STEPS; i++)                                                \
        __asm__ volatile("mov (%0), %0\n\t.rept " #N "\n\tnop\n\t.endr\n\t"        \
                         "mov (%1), %1\n\t.rept " #N "\n\tnop\n\t.endr"            \
                         : "+r"(a), "+r"(b));                                      \
    pa = a; pb = b;                                                                \
}
KERNEL(100) KERNEL(200) KERNEL(300) KERNEL(400) KERNEL(450) KERNEL(500)
KERNEL(550) KERNEL(600) KERNEL(700) KERNEL(800) KERNEL(1000)
KERNEL(460) KERNEL(470) KERNEL(480) KERNEL(490) KERNEL(510)

int main(void)
{
    srand(1);
    pa = make_chain();
    pb = make_chain();
    double tpc = 1.0 / cycles_per_tick();
    struct { int n; void (*fn)(void *); } k[] = {
        {100, k100}, {200, k200}, {300, k300}, {400, k400}, {450, k450}, {460, k460},
        {470, k470}, {480, k480}, {490, k490}, {500, k500}, {510, k510},
        {550, k550}, {600, k600}, {700, k700}, {800, k800}, {1000, k1000} };
    printf("filler N  cycles per pair of loads\n");
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
        printf("%8d  %10.0f\n", k[i].n, measure(k[i].fn, NULL, 7, NULL) / tpc / STEPS);
    return 0;
}
