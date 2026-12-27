/* branch.c - what does a mispredicted branch cost? Same data, same work; only order differs. */
#include <string.h>
#include "bench.h"

#define N 32768
static int data[N], sorted[N];
static volatile long sink;
static const int *cur;

/* Sum the elements >= 128. The empty asm makes the compiler keep a real branch
 * instead of quietly turning it into a conditional move. */
static void branchy(void *arg)
{
    (void)arg;
    long sum = 0;
    for (int i = 0; i < N; i++) {
        if (cur[i] >= 128) {
            __asm__ volatile("");
            sum += cur[i];
        }
    }
    sink = sum;
}

/* The same computation with no branch: a mask selects the value or zero. */
static void branchless(void *arg)
{
    (void)arg;
    long sum = 0;
    for (int i = 0; i < N; i++) {
        int v = cur[i];
        int mask = -(v >= 128);                 /* all ones if true, all zeros if false */
        sum += v & mask;
    }
    sink = sum;
}

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

int main(void)
{
    srand(1);
    for (int i = 0; i < N; i++) data[i] = rand() % 256;   /* taken half the time, at random */
    memcpy(sorted, data, sizeof data);
    qsort(sorted, N, sizeof sorted[0], cmp_int);

    double tpc = 1.0 / cycles_per_tick();
    printf("%-11s %-8s %s\n", "version", "data", "cycles/element");
    for (int v = 0; v < 2; v++)
        for (int d = 0; d < 2; d++) {
            cur = d ? sorted : data;
            double c = measure(v ? branchless : branchy, NULL, 51, NULL) / tpc / N;
            printf("%-11s %-8s %.2f\n", v ? "branchless" : "branchy", d ? "sorted" : "random", c);
        }
    return 0;
}
