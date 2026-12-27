/* access.c - read 4 KiB pages of a 2 GiB file four ways, inside a 256 MiB memory cgroup:
 *   mmap   map the file and touch the page: the kernel's page cache is the buffer pool
 *   mmapR  the same with madvise(MADV_RANDOM), which turns off readahead
 *   pread  a pread() per access into one buffer: page cache again, plus a system call each time
 *   pool   Lab 5's buffer pool (CLOCK, 50,000 frames = 195 MiB) reading with O_DIRECT, bypassing the page cache
 * Build: gcc -O2 -Wall -o access access.c -lm
 * Usage: access MODE PATTERN(uniform|zipf|scan) ACCESSES */
#define _GNU_SOURCE
#include <math.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>
#include "../lab05/bufpool.h"

static uint64_t rs = 12345;
static uint64_t xr(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }
static double uni(void) { return (xr() >> 11) * (1.0 / 9007199254740992.0); }
static double zn, eta, alpha, th = 0.99;
static void zinit(long n) { double z2 = 1 + pow(.5, th); zn = 0; for (long i = 1; i <= n; i++) zn += pow(i, -th); alpha = 1 / (1 - th); eta = (1 - pow(2.0 / n, 1 - th)) / (1 - z2 / zn); }
static long zipf(long n) { double u = uni(), uz = u * zn; if (uz < 1) return 0; if (uz < 1 + pow(.5, th)) return 1; return (long)(n * pow(eta * u - eta + 1, alpha)); }

int main(int argc, char **argv) {
    const char *mode = argv[1], *pat = argv[2]; long n = atol(argv[3]);
    int fd = open("data.bin", O_RDONLY); long npages = lseek(fd, 0, SEEK_END) / PAGE;
    if (!strcmp(pat, "zipf")) zinit(npages);
    uint8_t *map = NULL, *buf = aligned_alloc(PAGE, PAGE); Pool *bp = NULL;
    if (!strncmp(mode, "mmap", 4)) {
        map = mmap(NULL, npages * PAGE, PROT_READ, MAP_SHARED, fd, 0);
        if (!strcmp(mode, "mmapR")) madvise(map, npages * PAGE, MADV_RANDOM);
    }
    if (!strcmp(mode, "pool")) { bp = bp_open("data.bin", 50000, CLOCK); close(bp->fd); bp->fd = open("data.bin", O_RDONLY | O_DIRECT); }
    struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); uint64_t sum = 0;
    for (long i = 0; i < n; i++) {
        long pg = !strcmp(pat, "scan") ? i % npages : !strcmp(pat, "zipf") ? (zipf(npages) * 2654435761L) % npages : (long)(xr() % npages);
        if (map) sum += map[pg * PAGE + 64];
        else if (bp) { uint8_t *p = bp_fetch(bp, pg); sum += p[64]; bp_unpin(bp, pg, 0); }
        else { if (pread(fd, buf, PAGE, pg * PAGE) != PAGE) return 1; sum += buf[64]; }
    }
    clock_gettime(CLOCK_MONOTONIC, &b);
    struct rusage ru; getrusage(RUSAGE_SELF, &ru);
    double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
    printf("%-5s %-7s %8.0f pages/s  %6.2f us/access  major faults %7ld  pool reads %7lu  (checksum %lu)\n",
           mode, pat, n / s, s * 1e6 / n, ru.ru_majflt, bp ? (unsigned long)bp->reads : 0UL, (unsigned long)(sum % 1000));
    if (bp) bp_close(bp);
    return 0;
}
