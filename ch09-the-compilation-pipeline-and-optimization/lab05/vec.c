/* vec.c - which loops does the vectorizer take, and which does it refuse? */
#include <stddef.h>

int sum_int(const int *a, size_t n)            /* integer add is associative */
{
    int s = 0;
    for (size_t i = 0; i < n; i++) s += a[i];
    return s;
}

float sum_float(const float *a, size_t n)      /* float add is NOT associative */
{
    float s = 0;
    for (size_t i = 0; i < n; i++) s += a[i];
    return s;
}

void saxpy(float *y, const float *x, float a, size_t n)
{
    for (size_t i = 0; i < n; i++) y[i] = a * x[i] + y[i];
}

void prefix_sum(float *a, size_t n)            /* each step needs the previous one */
{
    for (size_t i = 1; i < n; i++) a[i] += a[i - 1];
}

size_t find_first(const int *a, size_t n, int key)   /* early exit */
{
    for (size_t i = 0; i < n; i++)
        if (a[i] == key) return i;
    return n;
}
