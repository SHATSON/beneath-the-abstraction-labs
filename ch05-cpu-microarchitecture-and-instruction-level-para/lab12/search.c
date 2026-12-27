/* search.c - four binary searches over the same sorted data, from L1-sized to DRAM-sized.
 * Each returns the index of the first element >= key (lower bound). */
#include <string.h>
#include "bench.h"

#define QUERIES (1 << 20)
static int *arr, *eyt;                       /* sorted array, and the same data in Eytzinger order */
static int n;
static int queries[QUERIES];
static volatile long sink;

/* 1. The textbook version: an unpredictable branch at every step. */
static int lb_branchy(int key)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (arr[mid] < key) lo = mid + 1; else hi = mid;
    }
    return lo;
}

/* 2. Branchless: the loop runs exactly log2(n) times, and the comparison picks the next
 *    base with a conditional move. Nothing to mispredict; each step waits for a load. */
static int lb_branchless(int key)
{
    const int *base = arr;
    int len = n;
    while (len > 1) {
        int half = len / 2;
        base = (base[half] < key) ? base + half : base;         /* compiles to cmov */
        len -= half;
    }
    return (int)(base - arr) + (*base < key);
}

/* 3. Branchless plus prefetching: fetch both places the next step might look at, so the
 *    memory system works on the next level while this one is still being decided. */
static int lb_prefetch(int key)
{
    const int *base = arr;
    int len = n;
    while (len > 1) {
        int half = len / 2;
        __builtin_prefetch(&base[half / 2]);
        __builtin_prefetch(&base[half + half / 2]);
        base = (base[half] < key) ? base + half : base;
        len -= half;
    }
    return (int)(base - arr) + (*base < key);
}

/* 4. Eytzinger layout: store the implicit search tree in breadth-first order (children of
 *    node k at 2k and 2k+1). The top levels share a few cache lines, and the 16 descendants
 *    four levels down sit in one 64-byte line, so a single prefetch covers four steps. */
static int build(int i, int k)              /* fill eyt[] by an in-order walk of the tree */
{
    if (k <= n) { i = build(i, 2 * k); eyt[k] = arr[i++]; i = build(i, 2 * k + 1); }
    return i;
}
static int lb_eytzinger(int key)
{
    int k = 1;
    while (k <= n) {
        __builtin_prefetch(&eyt[16 * k]);
        k = 2 * k + (eyt[k] < key);
    }
    k >>= __builtin_ffs(~k);                 /* undo the final run of right turns */
    return k ? eyt[k] / 2 : n;               /* arr is 0, 2, 4, ...: value / 2 = index */
}

#define RUNNER(name)                                                           \
static void run_##name(void *a)                                                \
{                                                                              \
    (void)a;                                                                   \
    long s = 0;                                                                \
    for (int i = 0; i < QUERIES; i++) s += name(queries[i]);                   \
    sink = s;                                                                  \
}
RUNNER(lb_branchy) RUNNER(lb_branchless) RUNNER(lb_prefetch) RUNNER(lb_eytzinger)

int main(void)
{
    double tpns = tsc_per_ns();
    srand(3);
    printf("%10s %9s  %8s %10s %9s %10s   (ns per search)\n",
           "elements", "size", "branchy", "branchless", "prefetch", "eytzinger");
    for (n = 1 << 12; n <= 1 << 26; n <<= 2) {
        arr = malloc((size_t)n * sizeof *arr);
        eyt = malloc(((size_t)n + 1) * sizeof *eyt);
        for (int i = 0; i < n; i++) arr[i] = 2 * i;            /* even numbers */
        build(0, 1);
        for (int i = 0; i < QUERIES; i++) queries[i] = rand() % (2 * n);
        for (int i = 0; i < 1000; i++) {                       /* all four must agree */
            int q = queries[i], r = lb_branchy(q);
            if (lb_branchless(q) != r || lb_prefetch(q) != r || lb_eytzinger(q) != r) {
                printf("MISMATCH for key %d\n", q); return 1;
            }
        }
        double t[4];
        void (*fn[4])(void *) = { run_lb_branchy, run_lb_branchless, run_lb_prefetch, run_lb_eytzinger };
        for (int v = 0; v < 4; v++) t[v] = measure(fn[v], NULL, 3, NULL) / tpns / QUERIES;
        printf("%10d %7zu KB %8.1f %10.1f %9.1f %10.1f\n", n, (size_t)n * 4 / 1024, t[0], t[1], t[2], t[3]);
        free(arr); free(eyt);
    }
    return 0;
}
