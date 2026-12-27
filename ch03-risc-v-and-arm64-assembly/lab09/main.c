/* main.c - print the exception level we're running at, over the PL011 UART.
 * Build: aarch64-linux-gnu-gcc -ffreestanding -nostdlib -mgeneral-regs-only -O2 \
 *          -Wl,--no-warn-rwx-segments -T link.ld -o el.elf start.S main.c
 * Run:   qemu-system-aarch64 -M virt,virtualization=on -cpu cortex-a57 \
 *          -nographic -semihosting -kernel el.elf
 */
#include <stdint.h>

#define PL011_DR ((volatile uint32_t *)0x09000000)   /* data register */
#define PL011_FR ((volatile uint32_t *)0x09000018)   /* flag register */
#define FR_TXFF  (1u << 5)                           /* transmit FIFO full */

static void putc_(char c)
{
    while (*PL011_FR & FR_TXFF)
        ;
    *PL011_DR = (uint32_t)c;
}

static void puts_(const char *s)
{
    for (; *s; s++) {
        if (*s == '\n') putc_('\r');
        putc_(*s);
    }
}

void report_el(void)
{
    uint64_t el;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(el));
    el = (el >> 2) & 3;                              /* bits [3:2] hold the level */
    static const char *names[] = { "EL0 (user)", "EL1 (kernel)", "EL2 (hypervisor)", "EL3 (secure monitor)" };
    puts_("running at ");
    puts_(names[el]);
    puts_("\n");
}
