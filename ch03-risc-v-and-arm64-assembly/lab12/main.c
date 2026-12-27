/* main.c - printf on bare-metal RISC-V, built on mini_printf and the Lab 6 UART.
 * Build: riscv64-unknown-elf-gcc -march=rv64imac_zicsr -mabi=lp64 -mcmodel=medany \
 *          -ffreestanding -nostdlib -O2 -Wl,--no-warn-rwx-segments -T link.ld \
 *          -o printf.elf start.S main.c mini_printf.c -lgcc
 * Run:   qemu-system-riscv64 -M virt -bios none -nographic -kernel printf.elf
 */
#include <stdarg.h>
#include <stdint.h>
#include "mini_printf.h"
#include "uart.h"

static int kprintf(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = mini_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    uart_puts(buf);
    return n;
}

extern char _start[], __stack_top[];

int main(void)
{
    uint64_t misa, hart, cycles;
    __asm__ volatile("csrr %0, misa" : "=r"(misa));
    __asm__ volatile("csrr %0, mhartid" : "=r"(hart));
    __asm__ volatile("csrr %0, mcycle" : "=r"(cycles));

    kprintf("kprintf on hart %lu, misa=0x%lx\n", hart, misa);
    kprintf("program image: %p .. %p (%lu bytes incl. stack)\n",
            (void *)_start, (void *)__stack_top, (unsigned long)(__stack_top - _start));
    kprintf("[%5d] [%-5d] [%05d] [%x] [%08X] [%s] [%c]\n", 42, 42, -42, 0xbeef, 0xcafe, "ok", '!');
    kprintf("cycles since reset: %lu\n", cycles);
    return 0;
}
