/* serial.c - the 16550 UART at COM1: polled output, interrupt-driven input added in Lab 3 */
#include "io.h"
#include "kernel.h"

#define COM1 0x3f8

void serial_init(void)
{
    outb(COM1 + 1, 0x00);       /* no interrupts yet */
    outb(COM1 + 3, 0x80);       /* DLAB on: next two registers are the baud divisor */
    outb(COM1 + 0, 0x01);       /* 115200 / 1 = 115200 baud */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);       /* 8 data bits, no parity, 1 stop bit; DLAB off */
    outb(COM1 + 2, 0xc7);       /* enable and clear the FIFOs */
    outb(COM1 + 4, 0x0b);       /* DTR, RTS, OUT2 (OUT2 gates the IRQ line) */
}

void serial_putc(char c)
{
    if (c == '\n') serial_putc('\r');
    while (!(inb(COM1 + 5) & 0x20)) ;   /* wait until the transmit register is empty */
    outb(COM1, (uint8_t)c);
}
