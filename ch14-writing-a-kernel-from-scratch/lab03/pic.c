/* pic.c - the legacy 8259 PIC pair, remapped, and the 8254 PIT timer */
#include "arch.h"
#include "io.h"
#include "kernel.h"

#define PIC1 0x20
#define PIC2 0xa0
#define IRQ_BASE 32                 /* IRQ 0-15 -> vectors 32-47, clear of CPU exceptions */

void pic_init(void)
{
    /* ICW1: start initialization, expect ICW4 */
    outb(PIC1, 0x11); io_wait(); outb(PIC2, 0x11); io_wait();
    /* ICW2: vector offsets */
    outb(PIC1 + 1, IRQ_BASE); io_wait(); outb(PIC2 + 1, IRQ_BASE + 8); io_wait();
    /* ICW3: the slave is on the master's IRQ 2 */
    outb(PIC1 + 1, 4); io_wait(); outb(PIC2 + 1, 2); io_wait();
    /* ICW4: 8086 mode */
    outb(PIC1 + 1, 0x01); io_wait(); outb(PIC2 + 1, 0x01); io_wait();
    /* mask everything; drivers unmask their own line */
    outb(PIC1 + 1, 0xfb); outb(PIC2 + 1, 0xff);   /* except IRQ 2, the cascade */
}

void pic_unmask(int irq)
{
    uint16_t port = irq < 8 ? PIC1 + 1 : PIC2 + 1;
    outb(port, inb(port) & ~(1 << (irq & 7)));
}

void pic_eoi(int irq)
{
    if (irq >= 8) outb(PIC2, 0x20);
    outb(PIC1, 0x20);               /* end of interrupt: the PIC may deliver the next one */
}

/* PIT channel 0 in mode 3 (square wave): input clock 1.193182 MHz / divisor */
volatile uint64_t ticks;
#define HZ 100

static struct regs *timer_irq(struct regs *r)
{
    ticks++;
    pic_eoi(0);
    return sched_tick(r);           /* Lab 7: the scheduler may switch threads here */
}

void timer_init(void)
{
    uint16_t divisor = 1193182 / HZ;
    outb(0x43, 0x36);               /* channel 0, low then high byte, mode 3 */
    outb(0x40, divisor & 0xff);
    outb(0x40, divisor >> 8);
    irq_register(IRQ_BASE + 0, timer_irq);
    pic_unmask(0);
}

void sleep_ms(uint64_t ms)
{
    uint64_t end = ticks + ms * HZ / 1000;
    while (ticks < end) hlt();      /* sleep until the next interrupt */
}
