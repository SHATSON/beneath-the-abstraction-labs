/* assoc.c - find the L1 cache's associativity from software.
 * Chase pointers around N cache lines spaced exactly 'spacing' bytes apart. If the spacing
 * is a multiple of (sets x line size), every line maps to the same set, and the set can
 * hold only 'ways' of them: one more line and every access misses. */
#include <string.h>
#include "bench.h"

#define STEPS 1000000
static char *buf;
static void **start;
static void *volatile sink;

static void chase(void *arg)
{
    (void)arg;
    void **p = start;
    for (int i = 0; i < STEPS; i++) p = (void **)*p;
    sink = p;
}

static double cycles_for(size_t n, size_t spacing, double cpt)
{
    size_t idx[64];
    for (size_t i = 0; i < n; i++) idx[i] = i;
    for (size_t i = n - 1; i > 0; i--) {                   /* random order defeats prefetch */
        size_t j = (size_t)rand() % (i + 1), t = idx[i]; idx[i] = idx[j]; idx[j] = t;
    }
    for (size_t i = 0; i < n; i++)
        *(void **)(buf + idx[i] * spacing) = buf + idx[(i + 1) % n] * spacing;
    start = (void **)(buf + idx[0] * spacing);
    return measure(chase, NULL, 11, NULL) * cpt / STEPS;
}

int main(void)
{
    buf = aligned_alloc(1 << 21, 64 << 20);
    memset(buf, 0, 64 << 20);
    double cpt = cycles_per_tick();
    srand(1);
    printf("%6s %18s %18s\n", "lines", "spacing 4096 B", "spacing 4160 B");
    for (size_t n = 2; n <= 24; n++)
        printf("%6zu %15.1f cy %15.1f cy\n", n, cycles_for(n, 4096, cpt), cycles_for(n, 4096 + 64, cpt));
    return 0;
}
