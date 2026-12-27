/* dio.c - read or write a block device with O_DIRECT, so that every request reaches the device.
 * Build: gcc -O2 -static -o dio dio.c       Usage: dio r|w DEVICE BLOCKSIZE COUNT */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: dio r|w DEVICE BLOCKSIZE COUNT\n"); return 2; }
    int wr = argv[1][0] == 'w';
    size_t bs = atol(argv[3]); long n = atol(argv[4]);
    int fd = open(argv[2], (wr ? O_WRONLY : O_RDONLY) | O_DIRECT);
    if (fd < 0) { perror(argv[2]); return 1; }
    void *buf;
    if (posix_memalign(&buf, 4096, bs)) return 1;
    memset(buf, 0xab, bs);
    struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
    for (long i = 0; i < n; i++)
        if ((wr ? write(fd, buf, bs) : read(fd, buf, bs)) != (ssize_t)bs) { perror("io"); return 1; }
    clock_gettime(CLOCK_MONOTONIC, &b);
    double s = (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
    printf("  %s %ld x %zu bytes: %.2f s, %.1f MB/s, %.0f requests/s\n", wr ? "write" : "read ", n, bs, s,
           n * bs / s / 1e6, n / s);
    return 0;
}
