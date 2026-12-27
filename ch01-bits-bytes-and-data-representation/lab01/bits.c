/* bits.c - show one value as binary, hex, unsigned and signed.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o bits bits.c
 * Usage: ./bits VALUE [WIDTH]   (WIDTH = 8, 16, 32 or 64; default 32)
 */
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void print_binary(uint64_t v, int width)
{
    for (int i = width - 1; i >= 0; i--) {
        putchar(((v >> i) & 1) ? '1' : '0');
        if (i % 4 == 0 && i != 0)
            putchar('_');                 /* group nibbles for readability */
    }
    putchar('\n');
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s VALUE [8|16|32|64]\n", argv[0]);
        return 2;
    }
    int width = argc > 2 ? atoi(argv[2]) : 32;
    if (width != 8 && width != 16 && width != 32 && width != 64) {
        fprintf(stderr, "width must be 8, 16, 32 or 64\n");
        return 2;
    }

    /* Parse with base 0 so 0x.., 0.. (octal) and decimal all work. */
    char *end;
    uint64_t raw;
    errno = 0;
    if (argv[1][0] == '-')
        raw = (uint64_t)strtoll(argv[1], &end, 0);   /* well defined: modulo 2^64 */
    else
        raw = strtoull(argv[1], &end, 0);
    if (errno != 0 || *end != '\0') {
        fprintf(stderr, "not a valid 64-bit number: %s\n", argv[1]);
        return 2;
    }

    uint64_t mask = (width == 64) ? UINT64_MAX : ((UINT64_C(1) << width) - 1);
    uint64_t u = raw & mask;                         /* keep the low WIDTH bits */

    /* Sign-extend by hand: if the top bit of the field is set, fill the
     * upper bits with ones. The final uint64 -> int64 conversion is
     * implementation-defined in C; GCC and Clang define it as modulo 2^64. */
    int negative = (u >> (width - 1)) & 1;
    int64_t s = (int64_t)(negative ? (u | ~mask) : u);

    printf("width    : %d bits\n", width);
    printf("binary   : ");
    print_binary(u, width);
    printf("hex      : 0x%0*" PRIX64 "\n", width / 4, u);
    printf("unsigned : %" PRIu64 "\n", u);
    printf("signed   : %" PRId64 "\n", s);
    return 0;
}
