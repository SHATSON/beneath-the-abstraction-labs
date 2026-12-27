/* main.c - trigger four kinds of exception and recover from each.
 * Build: riscv64-unknown-elf-gcc -march=rv64imac_zicsr -mabi=lp64 -mcmodel=medany \
 *          -ffreestanding -nostdlib -O2 -Wl,--no-warn-rwx-segments -T link.ld \
 *          -o traps.elf start.S trap.S main.c
 * Run:   qemu-system-riscv64 -M virt -bios none -nographic -kernel traps.elf
 */
#include <stdint.h>
#include "uart.h"

void trap_entry(void);

static const char *cause_name(uint64_t c)
{
    switch (c) {
    case 0:  return "instruction address misaligned";
    case 1:  return "instruction access fault";
    case 2:  return "illegal instruction";
    case 3:  return "breakpoint";
    case 4:  return "load address misaligned";
    case 5:  return "load access fault";
    case 6:  return "store address misaligned";
    case 7:  return "store access fault";
    case 11: return "environment call from M-mode";
    default: return "other";
    }
}

/* Called from trap_entry. Returns the address to resume at. */
uint64_t trap_handler(uint64_t mcause, uint64_t mepc, uint64_t mtval)
{
    static int count;
    if (++count > 10) {                     /* safety net: a trap loop means a bug */
        uart_puts("too many traps, stopping\n");
        *(volatile uint32_t *)0x100000 = 0x3333;   /* test device: power off, failure */
    }
    uart_puts("  trap: mcause=");
    uart_dec(mcause);
    uart_puts(" (");
    uart_puts(cause_name(mcause));
    uart_puts(")\n        mepc=");
    uart_hex(mepc);
    uart_puts(" mtval=");
    uart_hex(mtval);
    uart_puts("\n");

    /* Skip the instruction that trapped. With the C extension it may be
     * 2 bytes long: an instruction is 32-bit only if its low 2 bits are 11. */
    uint16_t low = *(volatile uint16_t *)mepc;
    return mepc + ((low & 3) == 3 ? 4 : 2);
}

int main(void)
{
    __asm__ volatile("csrw mtvec, %0" ::"r"(trap_entry));   /* install the handler */

    uart_puts("1. ecall\n");
    __asm__ volatile("ecall");

    uart_puts("2. ebreak\n");
    __asm__ volatile("ebreak");

    uart_puts("3. write to the read-only cycle counter\n");
    __asm__ volatile("csrw cycle, zero");

    uart_puts("4. load from an address with nothing behind it\n");
    volatile uint64_t *nowhere = (volatile uint64_t *)0x8;  /* NOT 0: see the text */
    uint64_t v = *nowhere;
    (void)v;

    uart_puts("survived all four traps\n");
    return 0;
}
