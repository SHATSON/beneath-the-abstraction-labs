/* uart.h - polled output on the NS16550A UART that QEMU's virt machine has at 0x10000000. */
#ifndef UART_H
#define UART_H
#include <stdint.h>

#define UART_BASE ((volatile uint8_t *)0x10000000)
#define UART_THR  0                 /* transmit holding register (write) */
#define UART_LSR  5                 /* line status register */
#define LSR_THRE  0x20              /* bit 5: transmitter ready for a byte */

static inline void uart_putc(char c)
{
    while (!(UART_BASE[UART_LSR] & LSR_THRE))
        ;                           /* busy-wait until the UART can take a byte */
    UART_BASE[UART_THR] = (uint8_t)c;
}

static inline void uart_puts(const char *s)
{
    for (; *s; s++) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s);
    }
}

static inline void uart_hex(uint64_t v)
{
    uart_puts("0x");
    for (int i = 60; i >= 0; i -= 4)
        uart_putc("0123456789abcdef"[(v >> i) & 0xF]);
}

static inline void uart_dec(uint64_t v)
{
    char buf[21];
    int i = 20;
    buf[i] = '\0';
    do { buf[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    uart_puts(buf + i);
}
#endif
