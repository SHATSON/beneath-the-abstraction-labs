/* overflow.c - unsigned wraparound vs signed overflow. */
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>

/* With -O2 the compiler may assume x + 1 never overflows, so this
 * function is often compiled to "return true". */
__attribute__((noinline)) bool always_bigger(int x) { return x + 1 > x; }

int main(void)
{
    volatile int one = 1;            /* volatile stops constant folding */
    unsigned u = UINT_MAX;

    printf("UINT_MAX + 1u          = %u   (defined: wraps modulo 2^32)\n", u + 1u);
    printf("always_bigger(INT_MAX) = %d\n", always_bigger(INT_MAX));

    /* Checked arithmetic: the portable way to detect overflow. */
    int result;
    if (__builtin_add_overflow(INT_MAX, one, &result))
        printf("__builtin_add_overflow detected overflow (wrapped result %d)\n", result);

    int a = INT_MAX;
    printf("INT_MAX + 1            = %d   (undefined behavior!)\n", a + one);
    return 0;
}
