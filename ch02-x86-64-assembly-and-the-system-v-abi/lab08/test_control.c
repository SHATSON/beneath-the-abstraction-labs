/* test_control.c - test calc() and fib() against C versions.
 * Build: cc -std=c17 -O2 -o test_control test_control.c control.o
 */
#include <stdio.h>

long calc(unsigned op, long a, long b);
long fib(long n);

static long calc_c(unsigned op, long a, long b)
{
    switch (op) {
    case 0: return a + b;
    case 1: return a - b;
    case 2: return a * b;
    case 3: return a & b;
    case 4: return a | b;
    default: return 0;
    }
}

static long fib_c(long n) { return n <= 1 ? n : fib_c(n - 1) + fib_c(n - 2); }

int main(void)
{
    int bad = 0;
    long vals[] = { -7, 0, 3, 12, 1000000007 };
    for (unsigned op = 0; op < 8; op++)
        for (int i = 0; i < 5; i++)
            for (int j = 0; j < 5; j++)
                if (calc(op, vals[i], vals[j]) != calc_c(op, vals[i], vals[j])) {
                    printf("calc mismatch op=%u\n", op);
                    bad = 1;
                }
    calc(0xFFFFFFFFu, 1, 2);   /* must take the default path, not jump wild */
    for (long n = 0; n <= 30; n++)
        if (fib(n) != fib_c(n)) { printf("fib mismatch n=%ld\n", n); bad = 1; }
    printf("calc: 200 cases, fib: 0..30  -> %s\n", bad ? "FAILED" : "all match C");
    printf("fib(40) = %ld\n", fib(40));
    return bad;
}
