/* overflow.c - three ways to check for signed overflow. Only one of them is correct C. */
#include <limits.h>
#include <stdio.h>

/* 1. The intuitive check: if adding 100 made it smaller, it wrapped around. But signed
 *    overflow is undefined behavior, so the compiler may assume it never happens, and then
 *    "x + 100 < x" is simply false. */
__attribute__((noinline)) int will_overflow_naive(int x)
{
    return x + 100 < x;
}

/* 2. Check before adding: no overflow can happen in the check itself. */
__attribute__((noinline)) int will_overflow_portable(int x)
{
    return x > INT_MAX - 100;
}

/* 3. Ask the compiler: GCC and Clang compute the result and report overflow. */
__attribute__((noinline)) int will_overflow_builtin(int x)
{
    int r;
    return __builtin_add_overflow(x, 100, &r);
}

int main(void)
{
    int values[] = { 0, INT_MAX - 100, INT_MAX - 99, INT_MAX };
    printf("%12s %6s %9s %8s\n", "x", "naive", "portable", "builtin");
    for (int i = 0; i < 4; i++)
        printf("%12d %6d %9d %8d\n", values[i], will_overflow_naive(values[i]),
               will_overflow_portable(values[i]), will_overflow_builtin(values[i]));
    return 0;
}
