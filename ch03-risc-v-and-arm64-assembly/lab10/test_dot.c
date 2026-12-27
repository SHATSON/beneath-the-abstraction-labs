/* test_dot.c - check dot_vec (NEON or RVV) against a double-precision reference.
 * Build: aarch64-linux-gnu-gcc -O2 -static -o dot-a64 test_dot.c dot-neon.o
 *        riscv64-linux-gnu-gcc -O2 -static -o dot-rv64 test_dot.c dot-rvv.o
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

float dot_vec(const float *a, const float *b, size_t n);

int main(void)
{
    static float a[1000], b[1000];
    for (int i = 0; i < 1000; i++) {
        a[i] = (float)((i * 37) % 101) / 10.0f - 5.0f;     /* values in [-5, 5] */
        b[i] = (float)((i * 53) % 97) / 10.0f - 4.8f;
    }
    int bad = 0;
    for (size_t n = 0; n <= 1000; n++) {                  /* every length, including the tails */
        double ref = 0;
        for (size_t i = 0; i < n; i++) ref += (double)a[i] * b[i];
        float got = dot_vec(a, b, n);
        if (fabs(got - ref) > 1e-3 * (1 + fabs(ref))) {    /* float sums in a different order */
            printf("n=%zu: got %f, expected %f\n", n, got, ref);
            bad = 1;
            break;
        }
    }
    printf("dot(a, b, 1000) = %.4f\n", dot_vec(a, b, 1000));
    printf("lengths 0..1000: %s\n", bad ? "FAILED" : "all match the reference");
    return bad;
}
