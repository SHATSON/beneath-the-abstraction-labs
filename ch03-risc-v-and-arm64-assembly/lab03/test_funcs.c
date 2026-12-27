/* test_funcs.c - test the assembly routines against C reference versions.
 * The same file tests Lab 3 (RISC-V) and Lab 4 (AArch64).
 * Build: riscv64-linux-gnu-gcc -O2 -static -o test-rv64 test_funcs.c rv64funcs.o
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

long fib(long n);
void bubble_sort(long *a, long n);
void str_reverse(char *s);

static int cmp_long(const void *x, const void *y)
{
    long a = *(const long *)x, b = *(const long *)y;
    return (a > b) - (a < b);
}

int main(void)
{
    int bad = 0;

    long f0 = 0, f1 = 1;                       /* fib: compare n = 0..90 */
    for (long n = 0; n <= 90; n++) {
        if (fib(n) != f0) { printf("fib(%ld) wrong\n", n); bad = 1; }
        long t = f0 + f1; f0 = f1; f1 = t;
    }

    srand(7);                                  /* sort: random arrays, sizes 0..40 */
    for (int trial = 0; trial < 2000; trial++) {
        long n = trial % 41, a[41], b[41];
        for (long i = 0; i < n; i++) a[i] = b[i] = (long)(rand() % 2001) - 1000;
        bubble_sort(a, n);
        qsort(b, (size_t)n, sizeof b[0], cmp_long);
        if (memcmp(a, b, (size_t)n * sizeof a[0])) { printf("sort wrong (n=%ld)\n", n); bad = 1; break; }
    }

    const char *words[] = { "", "a", "ab", "abc", "racecar", "Beneath the Abstraction" };
    for (size_t w = 0; w < sizeof words / sizeof words[0]; w++) {
        char s[64], r[64];
        size_t len = strlen(words[w]);
        strcpy(s, words[w]);
        for (size_t i = 0; i < len; i++) r[i] = words[w][len - 1 - i];
        r[len] = '\0';
        str_reverse(s);
        if (strcmp(s, r)) { printf("reverse wrong: '%s'\n", words[w]); bad = 1; }
    }

    char demo[] = "Beneath the Abstraction";
    str_reverse(demo);
    printf("fib(90) = %ld\nreverse  = %s\n", fib(90), demo);
    printf("%s\n", bad ? "FAILED" : "all tests passed");
    return bad;
}
