/* bw.c - memory bandwidth for read, write and copy, as the working set grows.
 * Build with -O3 -march=native so the loops use the widest vector loads and stores. */
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include <immintrin.h>
#include "bench.h"

static uint64_t *a, *b;
static size_t words;
static volatile uint64_t sink;

static void rd(void *arg)          /* read: sum everything (8 independent sums for ILP) */
{
    (void)arg;
    uint64_t s[8] = {0};
    for (size_t i = 0; i < words; i += 8)
        for (int k = 0; k < 8; k++) s[k] += a[i + k];
    sink = s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7];
}
static void wr(void *arg)          /* write: fill with a value */
{
    (void)arg;
    for (size_t i = 0; i < words; i++) a[i] = i;
}
static void wr_nt(void *arg)       /* write with non-temporal (streaming) stores */
{
    (void)arg;
    __m256i v = _mm256_set1_epi64x(42);
    for (size_t i = 0; i < words; i += 4) _mm256_stream_si256((__m256i *)&a[i], v);
    _mm_sfence();                  /* streaming stores are weakly ordered: fence at the end */
}
static void cp(void *arg)          /* copy with the C library */
{
    (void)arg;
    memcpy(b, a, words * 8);
}

int main(void)
{
    size_t max = 1UL << 30;
    a = mmap(NULL, max, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    b = mmap(NULL, max, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(a, max, MADV_HUGEPAGE);
    madvise(b, max, MADV_HUGEPAGE);
    memset(a, 1, max);                         /* touch every page before timing */
    memset(b, 1, max);
    double tpns = tsc_per_ns();
    printf("%10s %8s %8s %10s %8s   (GB/s; copy counts bytes read + written)\n",
           "size", "read", "write", "write-NT", "copy");
    for (size_t size = 16 << 10; size <= max; size *= 4) {
        words = size / 8;
        int reps = (int)(max / size) > 1000 ? 1000 : (int)(max / size);   /* at most 1000 calls, at least 1 */
        double g[4];
        void (*fn[4])(void *) = { rd, wr, wr_nt, cp };
        for (int k = 0; k < 4; k++) {
            uint64_t best = UINT64_MAX;
            for (int r = 0; r < 3; r++) {      /* best of 3 batches of 'reps' calls */
                uint64_t t0 = tsc_begin();
                for (int i = 0; i < reps; i++) fn[k](NULL);
                uint64_t t = tsc_end() - t0;
                if (t < best) best = t;
            }
            double bytes = (double)size * reps * (k == 3 ? 2 : 1);
            g[k] = bytes / (best / tpns);
        }
        printf("%9zuK %8.1f %8.1f %10.1f %8.1f\n", size >> 10, g[0], g[1], g[2], g[3]);
    }
    return 0;
}
