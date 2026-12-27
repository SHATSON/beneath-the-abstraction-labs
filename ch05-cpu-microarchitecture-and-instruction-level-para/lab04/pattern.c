/* pattern.c - how long a pattern can the branch predictor learn?
 * A branch follows a random taken/not-taken pattern of length L, repeated over and over.
 * Short patterns are learned perfectly; past some length, the predictor gives up. */
#include "bench.h"

#define STEPS (1 << 16)                       /* branches executed per measurement */
static unsigned char pat[1 << 16];
static int L;
static volatile long sink;

static void run(void *arg)
{
    (void)arg;
    long n = 0;
    int j = 0, mask = L - 1;                   /* L is a power of two */
    for (int i = 0; i < STEPS; i++) {
        if (pat[j]) { __asm__ volatile(""); n++; }
        j = (j + 1) & mask;
    }
    sink = n;
}

int main(void)
{
    srand(7);
    for (int i = 0; i < (1 << 16); i++) pat[i] = rand() & 1;
    double tpc = 1.0 / cycles_per_tick();
    printf("pattern length  cycles/branch\n");
    for (L = 2; L <= (1 << 16); L *= 2)
        printf("%14d  %13.2f\n", L, measure(run, NULL, 21, NULL) / tpc / STEPS);
    return 0;
}
