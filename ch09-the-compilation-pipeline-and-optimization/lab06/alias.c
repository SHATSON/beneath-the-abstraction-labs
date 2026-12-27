/* alias.c - what the compiler may assume about pointers, and what it must check. */
#include <stddef.h>

void add(float *dst, const float *a, const float *b, size_t n)
{
    for (size_t i = 0; i < n; i++) dst[i] = a[i] + b[i];
}

void add_restrict(float *restrict dst, const float *restrict a, const float *restrict b, size_t n)
{
    for (size_t i = 0; i < n; i++) dst[i] = a[i] + b[i];
}

/* Strict aliasing: an int and a float can't be the same object, says the C standard. */
int punned(int *i, float *f)
{
    *i = 1;
    *f = 2.0f;
    return *i;        /* the compiler may assume *f did not change *i */
}
