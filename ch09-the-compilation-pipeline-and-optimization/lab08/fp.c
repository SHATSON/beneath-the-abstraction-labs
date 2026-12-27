/* fp.c - what -ffast-math is allowed to change. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* Kahan summation: carry the rounding error of each addition in c.
 * Algebraically c is always 0, which is exactly what fast-math assumes. */
__attribute__((noinline)) float kahan_sum(const float *a, int n)
{
    float s = 0, c = 0;
    for (int i = 0; i < n; i++) {
        float y = a[i] - c;
        float t = s + y;
        c = (t - s) - y;
        s = t;
    }
    return s;
}

__attribute__((noinline)) float naive_sum(const float *a, int n)
{
    float s = 0;
    for (int i = 0; i < n; i++) s += a[i];
    return s;
}

/* Count NaNs: under fast-math the compiler may assume there are none. */
__attribute__((noinline)) int count_nan(const double *a, int n)
{
    int k = 0;
    for (int i = 0; i < n; i++) k += isnan(a[i]);
    return k;
}

int main(void)
{
    enum { N = 10000000 };
    float *a = malloc(N * sizeof *a);
    for (int i = 0; i < N; i++) a[i] = 0.1f;
    double exact = 0;
    for (int i = 0; i < N; i++) exact += a[i];          /* double is plenty here */
    printf("exact  %.1f\nnaive  %.1f\nkahan  %.1f\n", exact, naive_sum(a, N), kahan_sum(a, N));
    double d[4] = {1.0, NAN, 3.0, NAN};
    printf("count_nan = %d (expected 2)\n", count_nan(d, 4));
    return 0;
}
