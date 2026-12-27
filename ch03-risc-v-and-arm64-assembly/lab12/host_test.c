/* host_test.c - differential test: mini_snprintf vs glibc snprintf, on the host.
 * Build: cc -std=c17 -Wall -Wextra -O2 -fsanitize=address,undefined -o host_test host_test.c mini_printf.c
 */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mini_printf.h"

static int cases, failures;

/* Run the same format through both implementations and compare
 * the text AND the returned length. */
#define CHECK(...)                                                          \
    do {                                                                    \
        char want[256], got[256];                                           \
        int rw = snprintf(want, sizeof want, __VA_ARGS__);                  \
        int rg = mini_snprintf(got, sizeof got, __VA_ARGS__);               \
        cases++;                                                            \
        if (rw != rg || strcmp(want, got)) {                                \
            failures++;                                                     \
            printf("MISMATCH %s\n  glibc: [%s] %d\n  mini:  [%s] %d\n",     \
                   #__VA_ARGS__, want, rw, got, rg);                        \
        }                                                                   \
    } while (0)

int main(void)
{
    int ints[] = { 0, 1, -1, 42, -42, 1000000, INT_MAX, INT_MIN };
    const char *fmts_i[] = { "%d", "%5d", "%-5d|", "%05d", "%-05d|", "%i", "%12d", "%012d" };
    for (size_t f = 0; f < 8; f++)
        for (size_t i = 0; i < 8; i++)
            CHECK(fmts_i[f], ints[i]);

    unsigned us[] = { 0, 1, 255, 4096, 0xDEADBEEF, UINT_MAX };
    const char *fmts_u[] = { "%u", "%x", "%X", "%o", "%8x", "%08X", "%-8x|" };
    for (size_t f = 0; f < 7; f++)
        for (size_t i = 0; i < 6; i++)
            CHECK(fmts_u[f], us[i]);

    CHECK("%ld %lu %lx", LONG_MIN, ULONG_MAX, 0x123456789abcdefL);
    CHECK("%lld %llu %llx", LLONG_MIN, ULLONG_MAX, 0xfedcba9876543210ULL);
    CHECK("%zu %zx", (size_t)123456789, (size_t)0xabc);
    CHECK("[%c][%3c][%-3c]", 'A', 'B', 'C');
    CHECK("[%s][%10s][%-10s][%s]", "hi", "right", "left", "");
    CHECK("[%*d][%-*d][%*s]", 6, 42, 6, 42, -6, "neg");
    CHECK("%p", (void *)0x1234);
    CHECK("%p", (void *)UINTPTR_MAX);
    CHECK("100%% done, %d%%", 99);
    CHECK("no conversions at all");

    char small[8];                                   /* truncation keeps the full length */
    int r = mini_snprintf(small, sizeof small, "%s", "this is much too long");
    cases++;
    if (r != 21 || strcmp(small, "this is")) { failures++; printf("truncation wrong: [%s] %d\n", small, r); }

    printf("%d cases, %d mismatches\n", cases, failures);
    return failures != 0;
}
