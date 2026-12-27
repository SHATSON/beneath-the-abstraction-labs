/* main.c - periodic timer interrupts from the CLINT on QEMU's virt machine.
 * Build: riscv64-unknown-elf-gcc -march=rv64imac_zicsr -mabi=lp64 -mcmodel=medany \
 *          -ffreestanding -nostdlib -O2 -Wl,--no-warn-rwx-segments -T link.ld \
 *          -o timer.elf start.S trap.S main.c
 * Run:   qemu-system-riscv64 -M virt -bios none -nographic -kernel timer.elf
 */
#include <stdint.h>
#include "uart.h"

#define CLINT_MTIMECMP ((volatile uint64_t *)0x02004000)   /* hart 0's compare register */
#define CLINT_MTIME    ((volatile uint64_t *)0x0200BFF8)   /* free-running counter */
#define TIMEBASE_HZ    10000000ull                          /* virt: mtime ticks at 10 MHz */
#define INTERVAL       (TIMEBASE_HZ / 10)                   /* 100 ms */

#define MCAUSE_INTERRUPT (1ull << 63)                       /* top bit: interrupt, not exception */
#define IRQ_M_TIMER      7
#define MIE_MTIE         (1ull << 7)                        /* mie: machine timer interrupt enable */
#define MSTATUS_MIE      (1ull << 3)                        /* mstatus: global interrupt enable */

void trap_entry(void);
static volatile int ticks;
static uint64_t start;

uint64_t trap_handler(uint64_t mcause, uint64_t mepc, uint64_t mtval)
{
    (void)mtval;
    if (mcause == (MCAUSE_INTERRUPT | IRQ_M_TIMER)) {
        ticks++;
        uart_puts("  tick ");
        uart_dec((uint64_t)ticks);
        uart_puts(" at t = ");
        uart_dec((*CLINT_MTIME - start) / (TIMEBASE_HZ / 1000));
        uart_puts(" ms\n");
        *CLINT_MTIMECMP += INTERVAL;     /* schedule the next one; this also clears the pending bit */
        return mepc;                     /* an interrupt: resume exactly where we were */
    }
    uart_puts("unexpected trap, mcause=");
    uart_hex(mcause);
    uart_puts("\n");
    *(volatile uint32_t *)0x100000 = 0x3333;                /* power off, failure */
    return mepc;
}

int main(void)
{
    __asm__ volatile("csrw mtvec, %0" ::"r"(trap_entry));

    start = *CLINT_MTIME;
    *CLINT_MTIMECMP = start + INTERVAL;                     /* first interrupt in 100 ms */
    __asm__ volatile("csrs mie, %0" ::"r"(MIE_MTIE));       /* enable the timer source */
    __asm__ volatile("csrs mstatus, %0" ::"r"(MSTATUS_MIE)); /* enable interrupts globally */

    uart_puts("waiting for 10 timer interrupts...\n");
    while (ticks < 10)
        __asm__ volatile("wfi");                            /* sleep until an interrupt */

    __asm__ volatile("csrc mstatus, %0" ::"r"(MSTATUS_MIE)); /* interrupts off again */
    uart_puts("done: 10 ticks in ");
    uart_dec((*CLINT_MTIME - start) / (TIMEBASE_HZ / 1000));
    uart_puts(" ms of machine time\n");
    return 0;
}
