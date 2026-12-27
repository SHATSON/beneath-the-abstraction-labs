/* work.c - Lab 1: two small benchmarks for measuring noise.
       ./work cpu    about 140 ms of arithmetic in registers (no memory traffic)
       ./work mem    about 290 ms: build a random cycle through a 64 MB array, then follow it (cache and TLB misses) */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

int main(int argc, char **argv) {
    uint64_t x = 88172645463325252ull, sum = 0;
    if (argc > 1 && !strcmp(argv[1], "mem")) {
        size_t n = (64 << 20) / sizeof(uint32_t);
        uint32_t *a = malloc(n * sizeof *a);
        for (size_t i = 0; i < n; i++) a[i] = i;
        for (size_t i = n - 1; i > 0; i--) {           /* a random cyclic permutation (Sattolo's algorithm) */
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            size_t j = x % i; uint32_t t = a[i]; a[i] = a[j]; a[j] = t;
        }
        uint32_t p = 0;
        for (int k = 0; k < 400000; k++) { p = a[p]; sum += p; }   /* each read depends on the last */
    } else {
        for (int k = 0; k < 60000000; k++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; sum += x >> 60; }
    }
    printf("%llu\n", (unsigned long long)sum);
    return 0;
}
