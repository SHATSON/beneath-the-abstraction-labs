/* firmware.c - runs on the FPGA system in soc.v. */
#include <stdint.h>

#define UART_DATA   (*(volatile uint32_t *)0x10000004)
#define UART_STATUS (*(volatile uint32_t *)0x10000008)
#define LEDS        (*(volatile uint32_t *)0x1000000c)

static void putc_(char c)
{
    while (UART_STATUS & 1) { }          /* wait until the transmitter is idle */
    UART_DATA = (uint8_t)c;
}

static void puts_(const char *s) { while (*s) putc_(*s++); }

static void put_dec(uint32_t v)          /* RV32I has no divide: subtract powers of ten */
{
    static const uint32_t pow10[] = { 1000000000, 100000000, 10000000, 1000000, 100000,
                                      10000, 1000, 100, 10, 1 };
    int started = 0;
    for (int i = 0; i < 10; i++) {
        char d = '0';
        while (v >= pow10[i]) { v -= pow10[i]; d++; }
        if (d != '0' || started || i == 9) { putc_(d); started = 1; }
    }
}

int main(void)
{
    puts_("Hello from a pipelined RV32I on an iCE40!\r\n");
    uint32_t a = 0, b = 1;
    for (int n = 0; n < 40; n++) { uint32_t t = a + b; a = b; b = t; }
    puts_("fib(40) = ");
    put_dec(a);
    puts_("\r\n");
    for (uint32_t n = 0;; n++) LEDS = n >> 20;     /* blink forever */
}
