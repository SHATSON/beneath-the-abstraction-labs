/* clock.c - find the core's real clock frequency with no performance counters at all.
 * A register-to-register add whose input is the previous add's output takes one cycle
 * on every modern x86 core, so a long chain of them runs at exactly one add per cycle. */
#include "bench.h"

#define CHAIN 1000                    /* adds per loop iteration */
#define ITERS 10000                   /* 10 million dependent adds per run */
static volatile uint64_t three = 3;   /* volatile: the compiler can't treat it as a constant */

static void add_chain(void *arg)
{
    (void)arg;
    uint64_t x = 0, y = three;
    for (int i = 0; i < ITERS; i++)
        __asm__ volatile(".rept 1000\n\tadd %1, %0\n\t.endr" : "+r"(x) : "r"(y));
}

int main(void)
{
    double tpn = tsc_per_ns();
    printf("TSC frequency:         %.3f GHz\n", tpn);

    uint64_t med, best = measure(add_chain, NULL, 31, &med);
    double adds = (double)CHAIN * ITERS;
    printf("10M dependent adds:    min %.3f ms, median %.3f ms (31 runs)\n",
           best / tpn / 1e6, med / tpn / 1e6);
    printf("core clock (from min): %.2f GHz = %.3f core cycles per TSC tick\n",
           adds / (best / tpn), adds / best);
    return 0;
}
