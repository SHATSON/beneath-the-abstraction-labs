/* bitops.c - classic bit tricks, verified exhaustively and benchmarked. */
#define _POSIX_C_SOURCE 199309L
#include <stdint.h>
#include <stdio.h>
#include <time.h>

/* Kernighan: each iteration clears the lowest set bit. */
static inline int popcount_loop(uint32_t x)
{
    int c = 0;
    while (x) { x &= x - 1; c++; }
    return c;
}

/* SWAR: count bits in parallel inside one register. */
static inline int popcount_swar(uint32_t x)
{
    x = x - ((x >> 1) & 0x55555555u);                 /* 2-bit sums */
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u); /* 4-bit sums */
    x = (x + (x >> 4)) & 0x0F0F0F0Fu;                 /* 8-bit sums */
    return (int)((x * 0x01010101u) >> 24);            /* add the 4 bytes */
}

/* Count leading zeros by binary search. clz32(0) is defined as 32 here,
 * unlike __builtin_clz(0), which is undefined. */
static inline int clz32(uint32_t x)
{
    if (x == 0) return 32;
    int n = 0;
    if (x <= 0x0000FFFFu) { n += 16; x <<= 16; }
    if (x <= 0x00FFFFFFu) { n += 8;  x <<= 8;  }
    if (x <= 0x0FFFFFFFu) { n += 4;  x <<= 4;  }
    if (x <= 0x3FFFFFFFu) { n += 2;  x <<= 2;  }
    if (x <= 0x7FFFFFFFu) { n += 1; }
    return n;
}

/* Reverse bits by swapping ever-larger groups. */
static inline uint32_t rev32(uint32_t x)
{
    x = ((x >> 1) & 0x55555555u) | ((x & 0x55555555u) << 1);
    x = ((x >> 2) & 0x33333333u) | ((x & 0x33333333u) << 2);
    x = ((x >> 4) & 0x0F0F0F0Fu) | ((x & 0x0F0F0F0Fu) << 4);
    x = ((x >> 8) & 0x00FF00FFu) | ((x & 0x00FF00FFu) << 8);
    return (x >> 16) | (x << 16);
}

/* Smallest power of two >= x, for 1 <= x <= 2^31. Smear the top bit right. */
static inline uint32_t next_pow2(uint32_t x)
{
    if (x <= 1) return 1;
    x--;
    x |= x >> 1; x |= x >> 2; x |= x >> 4; x |= x >> 8; x |= x >> 16;
    return x + 1;
}

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

#define BENCH(name, expr)                                                   \
    do {                                                                    \
        double t0 = now();                                                  \
        uint64_t acc = 0;                                                   \
        for (uint32_t i = 0; i < N; i++) { uint32_t x = i * 2654435761u; acc += (expr); } \
        double dt = now() - t0;                                             \
        printf("  %-22s %6.2f ns/op  (checksum %llu)\n", name, dt * 1e9 / N, \
               (unsigned long long)acc);                                    \
    } while (0)

int main(void)
{
    /* 1. Exhaustive check of all 2^32 inputs against compiler builtins. */
    unsigned long errors = 0;
    uint32_t x = 0;
    do {
        if (popcount_swar(x) != __builtin_popcount(x)) errors++;
        if (x && clz32(x) != __builtin_clz(x)) errors++;
        if (rev32(rev32(x)) != x) errors++;
        x++;
    } while (x != 0);
    for (uint32_t v = 1; v <= (1u << 31); v++) {
        uint32_t p = next_pow2(v);
        if ((p & (p - 1)) != 0 || p < v || (p > 1 && p / 2 >= v)) { errors++; break; }
        if (v == (1u << 31)) break;
    }
    printf("exhaustive check: %lu errors\n", errors);

    /* 2. Benchmark: N pseudo-random inputs per function. */
    enum { N = 200000000 };
    printf("benchmark (%d ops each):\n", N);
    BENCH("popcount_loop", (uint64_t)popcount_loop(x));
    BENCH("popcount_swar", (uint64_t)popcount_swar(x));
    BENCH("__builtin_popcount", (uint64_t)__builtin_popcount(x));
    BENCH("clz32", (uint64_t)clz32(x | 1));
    BENCH("__builtin_clz", (uint64_t)__builtin_clz(x | 1));
    return errors != 0;
}
