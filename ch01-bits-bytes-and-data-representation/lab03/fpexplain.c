/* fpexplain.c - decode an IEEE 754 binary64 (double) into its fields.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o fpexplain fpexplain.c
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_field(uint64_t v, int bits)
{
    for (int i = bits - 1; i >= 0; i--)
        putchar(((v >> i) & 1) ? '1' : '0');
}

static void explain(double d)
{
    uint64_t b;
    memcpy(&b, &d, sizeof b);        /* the only portable way to view the bits */

    unsigned sign = (unsigned)(b >> 63);
    unsigned exp  = (unsigned)((b >> 52) & 0x7FF);
    uint64_t frac = b & ((UINT64_C(1) << 52) - 1);

    printf("value  : %.17g\n", d);
    printf("raw    : 0x%016" PRIX64 "\n", b);
    printf("fields : sign=%u | exponent=", sign);
    print_field(exp, 11);
    printf(" | fraction=");
    print_field(frac, 52);
    putchar('\n');

    if (exp == 0x7FF)
        printf("class  : %s\n", frac ? "NaN" : (sign ? "-infinity" : "+infinity"));
    else if (exp == 0 && frac == 0)
        printf("class  : %szero\n", sign ? "negative " : "positive ");
    else if (exp == 0)
        printf("class  : subnormal = (-1)^%u x 0x0.%013" PRIx64 " x 2^-1022\n", sign, frac);
    else
        printf("class  : normal    = (-1)^%u x 0x1.%013" PRIx64 " x 2^%d\n",
               sign, frac, (int)exp - 1023);
    printf("hexflt : %a\n", d);      /* C99 hex-float: exact, round-trippable */
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s NUMBER...\n", argv[0]);
        return 2;
    }
    for (int i = 1; i < argc; i++) {
        explain(strtod(argv[i], NULL));
        if (i + 1 < argc)
            putchar('\n');
    }
    return 0;
}
