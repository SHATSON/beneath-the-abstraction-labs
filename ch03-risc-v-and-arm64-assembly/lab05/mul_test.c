/* mul_test.c - check soft_mul against the hardware mul instruction and
 * against what GCC does when you forbid the M extension.
 * Build: riscv64-linux-gnu-gcc -O2 -static -o mul_test mul_test.c mul.o
 *        riscv64-linux-gnu-gcc -O2 -march=rv64i -mabi=lp64 -S -o - mul_c.c
 */
#define _POSIX_C_SOURCE 199309L
#include <stdint.h>
#include <stdio.h>
#include <time.h>

unsigned long soft_mul(unsigned long a, unsigned long b);

static uint64_t rng = 88172645463325252ull;     /* xorshift64 */
static uint64_t next(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(void)
{
    unsigned long edge[] = { 0, 1, 2, 3, 0xFFFFFFFFul, 0x100000000ul,
                             0x7FFFFFFFFFFFFFFFul, 0x8000000000000000ul, ~0ul };
    long bad = 0, n = 0;
    for (int i = 0; i < 9; i++)
        for (int j = 0; j < 9; j++, n++)
            bad += soft_mul(edge[i], edge[j]) != edge[i] * edge[j];
    for (int i = 0; i < 1000000; i++, n++) {
        unsigned long a = next(), b = next() >> (next() & 63);
        bad += soft_mul(a, b) != a * b;
    }
    printf("%ld products checked, %ld wrong\n", n, bad);

    volatile unsigned long sink = 0;
    double t0 = now();
    for (int i = 0; i < 2000000; i++) sink += soft_mul(next(), next());
    double t_soft = now() - t0;
    t0 = now();
    for (int i = 0; i < 2000000; i++) sink += next() * next();
    double t_hw = now() - t0;
    printf("soft_mul %.1f ns, mul instruction %.1f ns (under QEMU emulation)\n",
           t_soft * 1e9 / 2e6, t_hw * 1e9 / 2e6);
    return bad != 0;
}
