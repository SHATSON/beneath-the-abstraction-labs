/* input.c - PS/2 keyboard (IRQ 1) and serial (IRQ 4) input into one buffer */
#include "arch.h"
#include "io.h"
#include "kernel.h"

static char buf[256];
static volatile unsigned head, tail;    /* written by interrupt handlers, read by input_getc */

static void push(char c)
{
    if (head - tail < sizeof buf) buf[head++ % sizeof buf] = c;
}

int input_getc(void)                    /* -1 if nothing is waiting */
{
    if (tail == head) return -1;
    return buf[tail++ % sizeof buf];
}

/* Scan code set 1, make codes 0x00-0x39, US layout. */
static const char keymap[] = "\0\x1b" "1234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
static const char keymap_shift[] = "\0\x1b" "!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
static bool shift;

static struct regs *keyboard_irq(struct regs *r)
{
    uint8_t sc = inb(0x60);             /* reading the data port acknowledges the controller */
    if (sc == 0x2a || sc == 0x36) shift = true;            /* shift pressed  */
    else if (sc == 0xaa || sc == 0xb6) shift = false;      /* shift released */
    else if (sc < sizeof keymap - 1) {
        char c = (shift ? keymap_shift : keymap)[sc];
        if (c) push(c);
        if (debug_keys) kprintf("[key: scan code %02x -> '%c']\n", sc, c >= ' ' ? c : '?');
    }
    pic_eoi(1);
    return r;
}

static struct regs *serial_irq(struct regs *r)
{
    while (inb(0x3f8 + 5) & 1) {        /* data ready */
        char c = inb(0x3f8);
        push(c == '\r' ? '\n' : c == 0x7f ? '\b' : c);
    }
    pic_eoi(4);
    return r;
}

bool debug_keys;

void input_init(void)
{
    irq_register(32 + 1, keyboard_irq);
    pic_unmask(1);
    irq_register(32 + 4, serial_irq);
    outb(0x3f8 + 1, 0x01);              /* UART: interrupt when data is received */
    pic_unmask(4);
}
