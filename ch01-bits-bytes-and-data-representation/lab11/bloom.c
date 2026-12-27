/* bloom.c - a Bloom filter on a plain bit array, with measured vs predicted error.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o bloom bloom.c -lm
 * Usage: ./bloom [bits_per_item]   (default 10)
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    uint64_t *bits;
    uint64_t m;      /* number of bits */
    int k;           /* number of hash functions */
} bloom;

/* splitmix64: a fast, well-mixed 64-bit hash for integer keys. */
static uint64_t mix64(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

/* Double hashing (Kirsch & Mitzenmacher): k indexes from two hashes. */
static void bloom_add(bloom *b, uint64_t key)
{
    uint64_t h1 = mix64(key), h2 = mix64(h1) | 1;
    for (int i = 0; i < b->k; i++) {
        uint64_t idx = (h1 + (uint64_t)i * h2) % b->m;
        b->bits[idx >> 6] |= UINT64_C(1) << (idx & 63);   /* set bit idx */
    }
}

static int bloom_maybe_contains(const bloom *b, uint64_t key)
{
    uint64_t h1 = mix64(key), h2 = mix64(h1) | 1;
    for (int i = 0; i < b->k; i++) {
        uint64_t idx = (h1 + (uint64_t)i * h2) % b->m;
        if (!(b->bits[idx >> 6] & (UINT64_C(1) << (idx & 63))))
            return 0;                                      /* definitely absent */
    }
    return 1;                                              /* probably present */
}

int main(int argc, char **argv)
{
    const uint64_t n = 1000000;                    /* items inserted */
    double bits_per_item = argc > 1 ? atof(argv[1]) : 10.0;
    bloom b;
    b.m = (uint64_t)(bits_per_item * (double)n);
    b.k = (int)lround(bits_per_item * log(2.0));   /* optimal k = (m/n) ln 2 */
    if (b.k < 1) b.k = 1;
    b.bits = calloc((b.m + 63) / 64, sizeof(uint64_t));
    if (!b.bits) { perror("calloc"); return 1; }

    for (uint64_t i = 0; i < n; i++)
        bloom_add(&b, i);                          /* insert keys 0 .. n-1 */

    for (uint64_t i = 0; i < n; i++)               /* no false negatives, ever */
        if (!bloom_maybe_contains(&b, i)) { puts("BUG: false negative"); return 1; }

    const uint64_t probes = 10000000;
    uint64_t fp = 0;
    for (uint64_t i = n; i < n + probes; i++)      /* keys never inserted */
        fp += (uint64_t)bloom_maybe_contains(&b, i);

    double measured = (double)fp / (double)probes;
    double predicted = pow(1.0 - exp(-(double)b.k * (double)n / (double)b.m), b.k);
    printf("n=%llu  m=%llu bits (%.2f MB)  k=%d\n", (unsigned long long)n,
           (unsigned long long)b.m, (double)b.m / 8e6, b.k);
    printf("false-positive rate: measured %.5f  predicted %.5f\n", measured, predicted);
    free(b.bits);
    return 0;
}
