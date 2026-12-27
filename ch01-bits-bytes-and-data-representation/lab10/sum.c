/* sum.c - floating-point addition is not associative.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o sum sum.c
 * Then:  cc -std=c17 -O2 -ffast-math -o sum_fast sum.c   (and compare!)
 */
#include <stdio.h>

/* Kahan (compensated) summation: c carries the low-order bits that
 * were lost when adding y to the running sum. */
static float kahan_sum_float(float x, long n)
{
    float sum = 0.0f, c = 0.0f;
    for (long i = 0; i < n; i++) {
        float y = x - c;
        float t = sum + y;
        c = (t - sum) - y;   /* (t - sum) recovers the high part of y */
        sum = t;
    }
    return sum;
}

int main(void)
{
    const long n = 10000000;

    float naive = 0.0f;
    for (long i = 0; i < n; i++)
        naive += 0.1f;
    printf("naive float sum of 1e7 x 0.1f : %.4f\n", naive);
    printf("Kahan float sum of 1e7 x 0.1f : %.4f\n", kahan_sum_float(0.1f, n));
    printf("expected (0.1f is 0.100000001) : 1000000.0149\n\n");

    /* Order matters: sum 1/k^2 forward (large first) and backward (small first).
     * The exact limit is pi^2/6 = 1.6449340668... */
    float fwd = 0.0f, bwd = 0.0f;
    for (long k = 1; k <= n; k++)  fwd += 1.0f / ((float)k * (float)k);
    for (long k = n; k >= 1; k--)  bwd += 1.0f / ((float)k * (float)k);
    printf("sum 1/k^2, largest first  : %.9f\n", fwd);
    printf("sum 1/k^2, smallest first : %.9f\n", bwd);
    printf("pi^2/6                    : 1.644934067\n");
    return 0;
}
