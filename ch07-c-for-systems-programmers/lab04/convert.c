/* convert.c - C's integer promotion and conversion rules, five surprises. */
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    /* 1. Comparing signed with unsigned: -1 is converted to unsigned (SIZE_MAX). */
    if (-1 < sizeof(int)) printf("1. -1 < sizeof(int)\n");
    else                  printf("1. -1 >= sizeof(int)  (!)\n");

    /* 2. The same with plain unsigned int. */
    int i = -1;
    unsigned u = 1;
    printf("2. (-1 < 1u) is %d\n", i < u);

    /* 3. Small types are promoted to int before arithmetic. */
    uint8_t a = 200, b = 100;
    printf("3. a + b = %d, but (uint8_t)(a + b) = %d\n", a + b, (uint8_t)(a + b));

    /* 4. ...which can make unsigned arithmetic overflow a *signed* int: uint16_t * uint16_t
     *    is computed as int * int, and 65535 * 65535 doesn't fit in an int. Undefined! */
    volatile uint16_t x = 65535;
    uint32_t sq = x * x;
    printf("4. 65535 * 65535 = %u (should be 4294836225)\n", sq);

    /* 5. Plain char may be signed (x86-64) or unsigned (AArch64, RISC-V). */
    char c = (char)0xFF;
    printf("5. (char)0xFF == 0xFF is %s on this platform; c = %d\n",
           c == 0xFF ? "true" : "false", c);
    return 0;
}
