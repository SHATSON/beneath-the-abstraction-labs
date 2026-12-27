/* stride.c - touch one byte every 'stride' bytes of a 256 MiB array. The work (number of
 * bytes touched) shrinks as the stride grows; the memory traffic doesn't, until the stride
 * passes the size of a cache line. */
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include "bench.h"

#define SIZE (256UL << 20)
static unsigned char *a;
static size_t stride;

static void touch(void *arg)
{
    (void)arg;
    for (size_t i = 0; i < SIZE; i += stride) a[i]++;
}

int main(void)
{
    a = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(a, SIZE, MADV_HUGEPAGE);
    memset(a, 0, SIZE);
    double tpns = tsc_per_ns();
    printf("%8s %12s %14s %14s\n", "stride", "accesses", "total ms", "ns per access");
    for (stride = 1; stride <= 8192; stride *= 2) {
        double ms = measure(touch, NULL, 3, NULL) / tpns / 1e6;
        size_t n = SIZE / stride;
        printf("%8zu %12zu %14.1f %14.2f\n", stride, n, ms, ms * 1e6 / n);
    }
    return 0;
}
